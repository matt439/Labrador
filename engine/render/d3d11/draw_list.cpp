#include "engine/render/d3d11/backend.h"

#include "engine/math/rectanglef.h"
#include "engine/math/rectanglei.h"
#include "engine/math/vector2f.h"
#include "engine/render/font.h"
#include "engine/render/renderer_checks.h"
#include "engine/render/sprite_geometry.h"
#include "engine/render/sprite_vertex.h"
#include "engine/render/d3d11/throw_if_failed.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <tuple>

namespace labrador
{
	D3D11_VIEWPORT to_d3d_viewport(const Viewport& viewport)
	{
		const RectangleI pixels = viewport.pixel_rect();

		return { static_cast<float>(pixels.x),
			static_cast<float>(pixels.y),
			static_cast<float>((std::max)(0, pixels.width)),
			static_cast<float>((std::max)(0, pixels.height)),
			viewport.min_depth, viewport.max_depth };
	}

	namespace
	{
		// The vertex shader's one constant buffer holds a PixelsToClip.
		static_assert(sizeof(PixelsToClip) == 4 * sizeof(float),
			"The transform constant buffer is four floats");

		template <typename View>
		const RenderResources& require_resources(const View& view)
		{
			if (view.owner == nullptr || view.owner->resources == nullptr)
			{
				throw std::logic_error(
					"DrawList requires Renderer::set_resources to be set before drawing.");
			}
			return *view.owner->resources;
		}

		template <typename View, typename Text>
		void draw_text_impl(View& view, FontHandle font,
			const Text& text, const Vector2F& position, const Colour& tint,
			float scale, float rotation, const Vector2F& origin)
		{
			const RenderResources& resources = require_resources(view);
			const Font& the_font = *resources.font(font);
			const D3D11Texture* atlas =
				resources.impl()->texture(the_font.atlas());
			if (view.target_view != nullptr && atlas->view() == view.target_view)
			{
				throw std::logic_error(
					"DrawList::draw_text - a view cannot sample the render target it is drawing into.");
			}
			const ResolvedTexture<ID3D11ShaderResourceView*> resolved{
				atlas->view(), atlas->size() };
			record_text(view, the_font, resolved, text, position, tint,
				scale, rotation, origin);
		}
	}

	// --- DrawList::View ------------------------------------------------------

	void DrawList::View::draw(ID3D11ShaderResourceView* texture,
		const SpriteVertex* corners)
	{
		const size_t max_quad_vertices =
			static_cast<size_t>(max_batch_sprites) * vertices_per_sprite;
		if (texture != this->batch_texture ||
			this->batch_topology != RunTopology::quads ||
			this->batch.size() + vertices_per_sprite > max_quad_vertices)
		{
			this->flush();
			this->batch_texture = texture;
			this->batch_topology = RunTopology::quads;
		}

		this->batch.insert(this->batch.end(), corners,
			corners + vertices_per_sprite);
		this->touched = true;
	}

	void DrawList::View::draw_triangle(ID3D11ShaderResourceView* texture,
		const SpriteVertex* triangle)
	{
		const size_t max_triangle_vertices =
			((static_cast<size_t>(max_batch_sprites) * vertices_per_sprite) / 3) * 3;
		if (texture != this->batch_texture ||
			this->batch_topology != RunTopology::triangles ||
			this->batch.size() + 3 > max_triangle_vertices)
		{
			this->flush();
			this->batch_texture = texture;
			this->batch_topology = RunTopology::triangles;
		}

		this->batch.insert(this->batch.end(), triangle, triangle + 3);
		this->touched = true;
	}

	void DrawList::View::flush()
	{
		if (this->batch.empty())
		{
			return;
		}

		const int vertex_count = static_cast<int>(this->batch.size());
		const int max_vertices = max_batch_sprites * vertices_per_sprite;

		D3D11_MAP how = D3D11_MAP_WRITE_NO_OVERWRITE;
		if (this->buffer_position + vertex_count > max_vertices)
		{
			this->buffer_position = 0;
			how = D3D11_MAP_WRITE_DISCARD;
		}
		if (this->buffer_position == 0)
		{
			how = D3D11_MAP_WRITE_DISCARD;
		}

		D3D11_MAPPED_SUBRESOURCE mapped = {};
		ThrowIfFailed(this->context->Map(this->vertices.Get(), 0, how, 0,
			&mapped),
			"A view's vertex buffer could not be mapped");
		SpriteVertex* destination =
			static_cast<SpriteVertex*>(mapped.pData) +
			static_cast<size_t>(this->buffer_position);
		std::memcpy(destination, this->batch.data(),
			this->batch.size() * sizeof(SpriteVertex));
		this->context->Unmap(this->vertices.Get(), 0);

		this->context->PSSetShaderResources(0, 1, &this->batch_texture);

		if (this->batch_topology == RunTopology::quads)
		{
			const int sprites = vertex_count / vertices_per_sprite;
			this->context->DrawIndexed(
				static_cast<UINT>(sprites * indices_per_sprite), 0,
				static_cast<INT>(this->buffer_position));
			this->stats.sprite_quads += static_cast<std::uint32_t>(sprites);
		}
		else
		{
			this->context->Draw(static_cast<UINT>(vertex_count),
				static_cast<UINT>(this->buffer_position));
			this->stats.primitive_triangles +=
				static_cast<std::uint32_t>(vertex_count / 3);
		}
		++this->stats.draw_calls;

		this->buffer_position += vertex_count;
		this->batch.clear();
	}

	void DrawList::View::set_transform(const D3D11_VIEWPORT& pane)
	{
		const PixelsToClip values = pixels_to_clip(pane.Width, pane.Height);

		D3D11_MAPPED_SUBRESOURCE mapped = {};
		ThrowIfFailed(this->context->Map(this->transform.Get(), 0,
			D3D11_MAP_WRITE_DISCARD, 0, &mapped),
			"A view's transform buffer could not be mapped");
		std::memcpy(mapped.pData, &values, sizeof(values));
		this->context->Unmap(this->transform.Get(), 0);
	}

	void DrawList::View::apply_scissor()
	{
		const RectangleI clipped =
			intersect_clip_rect(this->viewport.pixel_rect(), this->clip_rect);
		const std::int64_t raw_left = static_cast<std::int64_t>(clipped.x);
		const std::int64_t raw_top = static_cast<std::int64_t>(clipped.y);
		const std::int64_t raw_right = raw_left + static_cast<std::int64_t>(clipped.width);
		const std::int64_t raw_bottom = raw_top + static_cast<std::int64_t>(clipped.height);
		const std::int64_t max_long = static_cast<std::int64_t>(
			(std::numeric_limits<LONG>::max)());
		const LONG left = static_cast<LONG>(std::clamp<std::int64_t>(raw_left, 0, max_long));
		const LONG top = static_cast<LONG>(std::clamp<std::int64_t>(raw_top, 0, max_long));
		const LONG right = static_cast<LONG>(
			std::clamp<std::int64_t>(raw_right, static_cast<std::int64_t>(left), max_long));
		const LONG bottom = static_cast<LONG>(
			std::clamp<std::int64_t>(raw_bottom, static_cast<std::int64_t>(top), max_long));
		const D3D11_RECT rect = { left, top, right, bottom };
		this->context->RSSetScissorRects(1, &rect);
	}

	void DrawList::View::bind(ID3D11RenderTargetView* render_target,
		const D3D11_VIEWPORT& pane)
	{
		if (this->bound)
		{
			return;
		}

		this->context->OMSetRenderTargets(1, &render_target, nullptr);
		this->context->RSSetViewports(1, &pane);
		this->set_transform(pane);
		this->viewport = Viewport(pane.TopLeftX, pane.TopLeftY, pane.Width,
			pane.Height, pane.MinDepth, pane.MaxDepth);

		const D3D11SpritePipeline& pipeline = this->owner->sprite_pipeline;
		const UINT stride = sizeof(SpriteVertex);
		const UINT offset = 0;
		ID3D11Buffer* vertex_buffer = this->vertices.Get();
		ID3D11Buffer* constant_buffer = this->transform.Get();
		ID3D11SamplerState* sampler = pipeline.sampler(this->filter);
		const float blend_factor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

		this->context->IASetInputLayout(pipeline.input_layout.Get());
		this->context->IASetPrimitiveTopology(
			D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		this->context->IASetVertexBuffers(0, 1, &vertex_buffer, &stride,
			&offset);
		this->context->IASetIndexBuffer(pipeline.indices.Get(),
			DXGI_FORMAT_R16_UINT, 0);
		this->context->VSSetShader(pipeline.vertex_shader.Get(), nullptr, 0);
		this->context->VSSetConstantBuffers(0, 1, &constant_buffer);
		this->context->PSSetShader(pipeline.pixel_shader.Get(), nullptr, 0);
		this->context->PSSetSamplers(0, 1, &sampler);
		this->context->OMSetBlendState(pipeline.blend.Get(), blend_factor,
			0xFFFFFFFFu);
		this->context->OMSetDepthStencilState(pipeline.depth.Get(), 0);
		this->context->RSSetState(pipeline.rasterizer.Get());
		this->apply_scissor();

		this->bound = true;
	}

	void DrawList::View::reset()
	{
		this->camera = Camera::default_camera;
		this->filter = TextureFilter::point;
		this->clip_rect.reset();
		this->target_handle = TextureHandle();
		this->target_view = nullptr;
		this->batch.clear();
		this->batch_texture = nullptr;
		this->batch_topology = RunTopology::quads;
		this->buffer_position = 0;
		this->touched = false;
		this->bound = false;
		this->stats = {};
	}

	Microsoft::WRL::ComPtr<ID3D11CommandList> DrawList::View::finish()
	{
		this->flush();

		Microsoft::WRL::ComPtr<ID3D11CommandList> commands;
		ThrowIfFailed(this->context->FinishCommandList(FALSE,
			commands.GetAddressOf()),
			"A view's command list could not be finished");
		this->bound = false;
		return commands;
	}

	void DrawList::View::discard()
	{
		if (!this->bound)
		{
			return;
		}

		Microsoft::WRL::ComPtr<ID3D11CommandList> stranded;
		static_cast<void>(this->context->FinishCommandList(FALSE,
			stranded.GetAddressOf()));
		this->bound = false;
	}

	// --- DrawList ------------------------------------------------------------

	void DrawList::set_viewport(const Viewport& viewport)
	{
		if (this->view_->viewport == viewport)
		{
			return;
		}
		this->view_->flush();

		const D3D11_VIEWPORT d3d_viewport = to_d3d_viewport(viewport);
		this->view_->context->RSSetViewports(1, &d3d_viewport);
		this->view_->set_transform(d3d_viewport);
		this->view_->viewport = viewport;
		this->view_->apply_scissor();
	}

	void DrawList::set_clip_rect(const RectangleI& rect)
	{
		if (this->view_->clip_rect == rect)
		{
			return;
		}
		this->view_->flush();
		this->view_->clip_rect = rect;
		this->view_->apply_scissor();
		++this->view_->stats.clip_changes;
	}

	void DrawList::clear_clip_rect()
	{
		if (!this->view_->clip_rect.has_value())
		{
			return;
		}
		this->view_->flush();
		this->view_->clip_rect.reset();
		this->view_->apply_scissor();
		++this->view_->stats.clip_changes;
	}

	std::optional<RectangleI> DrawList::clip_rect() const
	{
		return this->view_->clip_rect;
	}

	void DrawList::set_camera(const Camera& camera)
	{
		this->view_->camera = camera;
	}

	const Camera& DrawList::camera() const
	{
		return this->view_->camera;
	}

	const Viewport& DrawList::viewport() const
	{
		return this->view_->viewport;
	}

	void DrawList::set_filter(TextureFilter filter)
	{
		if (this->view_->filter == filter)
		{
			return;
		}
		this->view_->flush();
		this->view_->filter = filter;
		ID3D11SamplerState* sampler =
			this->view_->owner->sprite_pipeline.sampler(filter);
		this->view_->context->PSSetSamplers(0, 1, &sampler);
		++this->view_->stats.filter_changes;
	}

	TextureFilter DrawList::filter() const
	{
		return this->view_->filter;
	}

	void DrawList::draw_sprite(TextureHandle texture,
		const RectangleI& source,
		const RectangleF& destination,
		const Colour& tint,
		float rotation,
		const Vector2F& origin,
		SpriteFlip flip,
		float layer_depth)
	{
		std::ignore = layer_depth;

		const RenderResources& resources = require_resources(*this->view_);
		const D3D11Texture* resolved_texture =
			resources.impl()->texture(texture);
		if (this->view_->target_view != nullptr &&
			resolved_texture->view() == this->view_->target_view)
		{
			throw std::logic_error(
				"DrawList::draw_sprite - a view cannot sample the render target it is drawing into.");
		}

		const ResolvedTexture<ID3D11ShaderResourceView*> resolved{
			resolved_texture->view(), resolved_texture->size() };
		record_sprite(*this->view_, resolved, source, destination, tint,
			rotation, origin, flip);
	}

	void DrawList::draw_sprite(TextureHandle texture,
		const RectangleF& destination,
		const Colour& tint,
		float rotation,
		const Vector2F& origin,
		SpriteFlip flip)
	{
		const RenderResources& resources = require_resources(*this->view_);
		const Vector2I size =
			resources.impl()->texture(texture)->texel_size();
		this->draw_sprite(texture, RectangleI(0, 0, size.x, size.y),
			destination, tint, rotation, origin, flip, 0.0f);
	}

	void DrawList::draw_sprite(TextureHandle texture,
		const Vector2F& position,
		const Colour& tint,
		float rotation,
		const Vector2F& origin,
		SpriteFlip flip)
	{
		const RenderResources& resources = require_resources(*this->view_);
		const Vector2I size =
			resources.impl()->texture(texture)->texel_size();
		this->draw_sprite(texture, RectangleI(0, 0, size.x, size.y),
			RectangleF(position.x, position.y,
				static_cast<float>(size.x), static_cast<float>(size.y)),
			tint, rotation, origin, flip, 0.0f);
	}

	void DrawList::draw_rect(const RectangleF& destination,
		const Colour& colour, float rotation, const Vector2F& origin)
	{
		const RenderResources& resources = require_resources(*this->view_);
		this->draw_sprite(resources.white_texture(),
			RectangleI(0, 0, 1, 1), destination, colour, rotation, origin,
			SpriteFlip::none, 0.0f);
	}

	void DrawList::draw_triangles(std::span<const PrimitiveVertex> vertices)
	{
		if (vertices.empty())
		{
			return;
		}
		const RenderResources& resources = require_resources(*this->view_);
		const D3D11Texture* white =
			resources.impl()->texture(resources.white_texture());
		if (this->view_->target_view != nullptr &&
			white->view() == this->view_->target_view)
		{
			throw std::logic_error(
				"DrawList::draw_triangles - a view cannot sample the render target it is drawing into.");
		}
		record_triangles(*this->view_, white->view(), vertices);
	}

	void DrawList::draw_polygon(std::span<const Vector2F> points,
		const Colour& colour)
	{
		if (points.size() < 3)
		{
			return;
		}
		const RenderResources& resources = require_resources(*this->view_);
		const D3D11Texture* white =
			resources.impl()->texture(resources.white_texture());
		if (this->view_->target_view != nullptr &&
			white->view() == this->view_->target_view)
		{
			throw std::logic_error(
				"DrawList::draw_polygon - a view cannot sample the render target it is drawing into.");
		}
		record_polygon(*this->view_, white->view(), points, colour);
	}

	void DrawList::draw_text(FontHandle font,
		const std::wstring& text,
		const Vector2F& position,
		const Colour& tint,
		float scale,
		float rotation,
		const Vector2F& origin,
		float layer_depth)
	{
		std::ignore = layer_depth;
		draw_text_impl(*this->view_, font, text, position, tint, scale,
			rotation, origin);
	}

	void DrawList::draw_text(FontHandle font,
		std::string_view text,
		const Vector2F& position,
		const Colour& tint,
		float scale,
		float rotation,
		const Vector2F& origin,
		float layer_depth)
	{
		std::ignore = layer_depth;
		draw_text_impl(*this->view_, font, text, position, tint, scale,
			rotation, origin);
	}
}
