#include "engine/render/d3d11/backend.h"

#include "engine/core/diagnostic.h"
#include "engine/math/rectanglef.h"
#include "engine/math/rectanglei.h"
#include "engine/math/vector2f.h"
#include "engine/render/font.h"
#include "engine/render/dxgi_device_kind.h"
#include "engine/render/renderer_checks.h"
#include "engine/render/sprite_geometry.h"
#include "engine/render/sprite_vertex.h"
#include "engine/render/text_encoding.h"
#include "engine/render/throw_if_failed.h"

// The shaders, as bytes this build compiled (cmake/compile_shaders.cmake).
// Nothing is read from disk at run time and nothing is deployed beside the
// executable.
#include "engine/render/d3d11/post_crt_pixel_shader.h"
#include "engine/render/d3d11/post_identity_pixel_shader.h"
#include "engine/render/d3d11/post_vertex_shader.h"
#include "engine/render/d3d11/sprite_pixel_shader.h"
#include "engine/render/d3d11/sprite_vertex_shader.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace labrador
{
	static_assert(dxgi_adapter_flag_software ==
		static_cast<std::uint32_t>(DXGI_ADAPTER_FLAG_SOFTWARE),
		"dxgi_device_kind.h's flag value is DXGI's.");

	std::optional<std::uint32_t> texture_limit_for_feature_level(
		D3D_FEATURE_LEVEL feature_level)
	{
		switch (feature_level)
		{
		case D3D_FEATURE_LEVEL_10_0:
		case D3D_FEATURE_LEVEL_10_1:
			return 8192u;
		case D3D_FEATURE_LEVEL_11_0:
		case D3D_FEATURE_LEVEL_11_1:
		case D3D_FEATURE_LEVEL_12_0:
		case D3D_FEATURE_LEVEL_12_1:
			return static_cast<std::uint32_t>(D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION);
		default:
			return std::nullopt;
		}
	}

	namespace
	{
		RenderDeviceInfo selected_device(ID3D11Device* device, bool vsync)
		{
			Microsoft::WRL::ComPtr<IDXGIDevice> dxgi_device;
			ThrowIfFailed(device->QueryInterface(
				IID_PPV_ARGS(dxgi_device.GetAddressOf())),
				"The device's DXGI interface could not be read");

			Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
			ThrowIfFailed(dxgi_device->GetAdapter(adapter.GetAddressOf()),
				"The device's adapter could not be read");

			Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter1;
			ThrowIfFailed(adapter.As(&adapter1),
				"The adapter's DXGI 1.1 interface could not be read");

			DXGI_ADAPTER_DESC1 description = {};
			ThrowIfFailed(adapter1->GetDesc1(&description),
				"The adapter's description could not be read");

			RenderDeviceInfo info;
			info.backend = "d3d11";
			info.present_mode = "dxgi_sync_interval";
			info.requested_swap_interval = vsync ? 1 : 0;
			info.api = "Direct3D 11";
			info.device_name = narrow(description.Description);
			info.vendor_id = description.VendorId;
			info.device_id = description.DeviceId;
			info.kind = dxgi_device_kind(description.Flags,
				description.VendorId, description.DeviceId, info.device_name);
#if defined(LABRADOR_D3D_SOFTWARE_TEST)
			report_diagnostic("Direct3D 11 software-test device: " + info.device_name +
				(info.kind == RenderDeviceKind::software ? " (software)" : " (hardware)"));
#endif
			return info;
		}

		// Where the engine's values become the backend's. It belongs here and
		// not on the math type: a Viewport::d3d_viewport() would put
		// <d3d11.h> in a library documented as depending on nothing, and this
		// file is its only caller. Every other backend writes its own; none
		// inherits this.
		//
		// D3D11_VIEWPORT's four extent members are FLOAT and a fractional
		// viewport is legal, so this backend could keep the fraction - as could
		// d3d12, whose D3D12_VIEWPORT is this struct spelt differently, and
		// vulkan, whose VkViewport is float too. GL is the one that cannot:
		// glViewport takes GLint and GLsizei. None of the three keeps it,
		// because then they would disagree about a pane and the seam's whole
		// claim is that they cannot (viewport.h). A no-op on every viewport
		// whose edges are whole pixels already.
		D3D11_VIEWPORT to_d3d_viewport(const Viewport& viewport)
		{
			const RectangleI pixels = viewport.pixel_rect();

			return { static_cast<float>(pixels.x),
				static_cast<float>(pixels.y),
				static_cast<float>((std::max)(0, pixels.width)),
				static_cast<float>((std::max)(0, pixels.height)),
				viewport.minDepth, viewport.maxDepth };
		}

		// Opaque black, spelt out: the clear colour is a term RenderPixelTests
		// pins, so it is worth being able to read it here rather than in a
		// table of a hundred and forty names. begin_frame clears to it, and so
		// does a resize that restarts a frame.
		const float clear_colour[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

		// The vertex shader's one constant buffer holds a PixelsToClip.
		// Sixteen bytes, which is the smallest a constant buffer is allowed
		// to be.
		static_assert(sizeof(PixelsToClip) == 4 * sizeof(float),
			"The transform constant buffer is four floats");

		template <typename Text>
		void draw_text_impl(DrawList::View& view, FontHandle font,
			const Text& text, const Vector2F& position, const Colour& tint,
			float scale, float rotation, const Vector2F& origin)
		{
			const RenderResources& resources = *view.owner->resources;
			const Font& the_font = *resources.font(font);
			const D3D11Texture* atlas =
				resources.impl()->texture(the_font.atlas());
			if (view.target_srv != nullptr && atlas->view() == view.target_srv)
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

	// Nothing is recorded until a flush, so a view the scene declared and then
	// drew nothing into records nothing at all - which is what makes declaring
	// the capacity up front cheap.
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

		// DISCARD ON A WRAP OR AT THE TOP OF A FRAME, NO_OVERWRITE OTHERWISE,
		// and the distinction is what keeps a flush from stalling. NO_OVERWRITE
		// promises the driver that nothing already queued reads the range about
		// to be written, so it need not wait; DISCARD asks for fresh memory,
		// which is the only honest answer once the buffer is full and the
		// earlier ranges are still being read by draws recorded this frame. THE
		// SECOND DISCARD CASE IS THE FIRST WRITE AFTER A reset(), which
		// begin_frame calls on every view: position zero is either a wrap that
		// has just happened or a frame that has just started, and both want the
		// same answer for the same reason.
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

		Renderer::Impl& owner_impl = *this->owner;

		const UINT stride = sizeof(SpriteVertex);
		const UINT offset = 0;
		ID3D11Buffer* vertex_buffer = this->vertices.Get();
		ID3D11Buffer* constant_buffer = this->transform.Get();
		ID3D11SamplerState* sampler = owner_impl.sampler(this->filter);
		const float blend_factor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

		// SET IN FULL ON EVERY FLUSH rather than once per view. A flush is
		// already a draw call, these are a dozen more commands into the same
		// deferred context, and the alternative is a rule about which of them
		// survives a viewport change and which does not - which is the kind of
		// rule separate copies of a protocol disagree about.
		this->context->IASetInputLayout(owner_impl.input_layout.Get());
		this->context->IASetPrimitiveTopology(
			D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		this->context->IASetVertexBuffers(0, 1, &vertex_buffer, &stride,
			&offset);
		this->context->IASetIndexBuffer(owner_impl.indices.Get(),
			DXGI_FORMAT_R16_UINT, 0);

		this->context->VSSetShader(owner_impl.vertex_shader.Get(), nullptr, 0);
		this->context->VSSetConstantBuffers(0, 1, &constant_buffer);

		this->context->PSSetShader(owner_impl.pixel_shader.Get(), nullptr, 0);
		this->context->PSSetShaderResources(0, 1, &this->batch_texture);
		this->context->PSSetSamplers(0, 1, &sampler);

		this->context->OMSetBlendState(owner_impl.blend.Get(), blend_factor,
			0xFFFFFFFFu);
		this->context->OMSetDepthStencilState(owner_impl.depth.Get(), 0);
		this->context->RSSetState(owner_impl.rasterizer.Get());
		this->apply_scissor();

		if (this->batch_topology == RunTopology::quads)
		{
			const int sprites = vertex_count / vertices_per_sprite;
			this->context->DrawIndexed(
				static_cast<UINT>(sprites * indices_per_sprite), 0,
				static_cast<INT>(this->buffer_position));
		}
		else
		{
			this->context->Draw(static_cast<UINT>(vertex_count),
				static_cast<UINT>(this->buffer_position));
		}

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
		const LONG left = static_cast<LONG>((std::max)(0, clipped.x));
		const LONG top = static_cast<LONG>((std::max)(0, clipped.y));
		const LONG right = static_cast<LONG>(
			(std::max)(static_cast<int>(left), clipped.x + clipped.width));
		const LONG bottom = static_cast<LONG>(
			(std::max)(static_cast<int>(top), clipped.y + clipped.height));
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
		this->apply_scissor();
		this->bound = true;
	}

	void DrawList::View::reset()
	{
		this->camera = Camera::default_camera;
		this->filter = TextureFilter::point;
		this->clip_rect.reset();
		this->target_handle = TextureHandle();
		this->target_srv = nullptr;
		this->batch.clear();
		this->batch_texture = nullptr;
		this->batch_topology = RunTopology::quads;
		this->buffer_position = 0;
		this->touched = false;
		this->bound = false;
	}

	Microsoft::WRL::ComPtr<ID3D11CommandList> DrawList::View::finish()
	{
		this->flush();

		Microsoft::WRL::ComPtr<ID3D11CommandList> commands;
		// FALSE: the deferred context's state is not restored afterwards, and
		// `bound` is cleared below to say so - set_view_count binds again on
		// the next frame, which is the only thing that puts a render target
		// back on this context.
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

		// NO flush() FIRST, AND THE HRESULT IS NOT CHECKED. Both follow from
		// this being the throwing-away path. What is still batched is CPU
		// memory that reset() is about to clear, and mapping a buffer to record
		// a draw call nobody will execute is work for nothing; and the one way
		// FinishCommandList fails here is a device this frame's exception was
		// probably reporting in the first place, on a context OnDeviceLost is
		// about to release. Turning that into a throw out of begin_frame would
		// make an abandoned frame kill the process on one of the backends that
		// have device loss at all - this one, d3d12, vulkan from
		// VK_ERROR_DEVICE_LOST rather than from DXGI, and gl in a browser, whose
		// WebGL2 context can be taken away.
		Microsoft::WRL::ComPtr<ID3D11CommandList> stranded;
		static_cast<void>(this->context->FinishCommandList(FALSE,
			stranded.GetAddressOf()));
		this->bound = false;
	}

	// --- DrawList ------------------------------------------------------------

	void DrawList::set_viewport(const Viewport& viewport)
	{
		// Both, and in this order. RSSetViewports is what the rasteriser clips
		// against; the constant buffer is what the vertex shader projects with,
		// and on a deferred context nothing can read the first one back to
		// derive the second. Everything already recorded belongs to the old
		// viewport, so it goes out first.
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
	}

	std::optional<RectangleI> DrawList::clip_rect() const
	{
		return this->view_->clip_rect;
	}

	void DrawList::set_camera(const Camera& camera)
	{
		// No flush: the camera is applied to the geometry as each draw is
		// recorded, not by any state the batch holds.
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
		// One sampler per draw call, so a change is a flush - which is why the
		// seam says to group by filter if it matters.
		this->view_->flush();
		this->view_->filter = filter;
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
		// Orders nothing; engine/render/SEAM.md#6 says why it is a parameter.
		std::ignore = layer_depth;

		const D3D11Texture* resolved_texture =
			this->view_->owner->resources->impl()->texture(texture);
		if (this->view_->target_srv != nullptr &&
			resolved_texture->view() == this->view_->target_srv)
		{
			throw std::logic_error(
				"DrawList::draw_sprite - a view cannot sample the render target it is drawing into.");
		}

		const ResolvedTexture<ID3D11ShaderResourceView*> resolved{
			resolved_texture->view(), resolved_texture->size() };
		record_sprite(*this->view_, resolved, source, destination, tint,
			rotation, origin, flip);
	}

	void DrawList::draw_rect(const RectangleF& destination,
		const Colour& colour, float rotation, const Vector2F& origin)
	{
		this->draw_sprite(this->view_->owner->resources->white_texture(),
			RectangleI(0, 0, 1, 1), destination, colour, rotation, origin,
			SpriteFlip::none, 0.0f);
	}

	void DrawList::draw_triangles(std::span<const PrimitiveVertex> vertices)
	{
		if (vertices.empty())
		{
			return;
		}
		const D3D11Texture* white =
			this->view_->owner->resources->impl()->texture(
				this->view_->owner->resources->white_texture());
		record_triangles(*this->view_, white->view(), vertices);
	}

	void DrawList::draw_polygon(std::span<const Vector2F> points,
		const Colour& colour)
	{
		if (points.size() < 3)
		{
			return;
		}
		const D3D11Texture* white =
			this->view_->owner->resources->impl()->texture(
				this->view_->owner->resources->white_texture());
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

	// --- Renderer::Impl ------------------------------------------------------

	Renderer::Impl::Impl()
	{
		this->device_resources.RegisterDeviceNotify(this);
	}

	ID3D11SamplerState* Renderer::Impl::sampler(TextureFilter filter) const
	{
		// Two samplers, made with the device and remade with it in
		// create_device_dependent_resources like everything else. Nothing
		// outside this class holds one, so no raw pointer outlives a device
		// loss.
		return filter == TextureFilter::linear
			? this->linear_sampler.Get()
			: this->point_sampler.Get();
	}

	void Renderer::Impl::create_device_dependent_resources()
	{
		ID3D11Device1* device = this->device_resources.GetD3DDevice();

		ThrowIfFailed(device->CreateVertexShader(sprite_vertex_shader,
			sizeof(sprite_vertex_shader), nullptr,
			this->vertex_shader.ReleaseAndGetAddressOf()),
			"The sprite vertex shader could not be created");
		ThrowIfFailed(device->CreatePixelShader(sprite_pixel_shader,
			sizeof(sprite_pixel_shader), nullptr,
			this->pixel_shader.ReleaseAndGetAddressOf()),
			"The sprite pixel shader could not be created");

		// The post stage's shaders and its one constant buffer, made whether
		// or not a chain is set: they are small, and making them here keeps
		// set_post_effects from being the first thing to create a shader.
		ThrowIfFailed(device->CreateVertexShader(post_vertex_bytecode,
			sizeof(post_vertex_bytecode), nullptr,
			this->post_vertex_shader.ReleaseAndGetAddressOf()),
			"The post vertex shader could not be created");
		ThrowIfFailed(device->CreatePixelShader(post_identity_bytecode,
			sizeof(post_identity_bytecode), nullptr,
			this->post_identity_shader.ReleaseAndGetAddressOf()),
			"The identity post shader could not be created");
		ThrowIfFailed(device->CreatePixelShader(post_crt_bytecode,
			sizeof(post_crt_bytecode), nullptr,
			this->post_crt_shader.ReleaseAndGetAddressOf()),
			"The CRT post shader could not be created");

		this->material_shaders.clear();
		for (std::size_t i = 0; i < this->materials.size(); ++i)
		{
			const MaterialSource source = this->materials.source(i);
			Microsoft::WRL::ComPtr<ID3D11PixelShader> shader;
			const std::string what = "The post material '" +
				std::string(source.name) + "' could not be restored";
			ThrowIfFailed(device->CreatePixelShader(source.bytes.data(),
				source.bytes.size(), nullptr, shader.GetAddressOf()),
				what.c_str());
			this->material_shaders.push_back(std::move(shader));
		}

		D3D11_BUFFER_DESC post_constants_description = {};
		post_constants_description.ByteWidth = sizeof(PostFrameConstants);
		post_constants_description.Usage = D3D11_USAGE_DYNAMIC;
		post_constants_description.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		post_constants_description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		ThrowIfFailed(device->CreateBuffer(&post_constants_description, nullptr,
			this->post_constants.ReleaseAndGetAddressOf()),
			"The post constant buffer could not be created");

		// The three fields of SpriteVertex, located by offsetof rather than by
		// position, which is why sprite_vertex.h is free to declare them in any
		// order it likes.
		const D3D11_INPUT_ELEMENT_DESC elements[] =
		{
			{ "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0,
				offsetof(SpriteVertex, position),
				D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0,
				offsetof(SpriteVertex, colour),
				D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0,
				offsetof(SpriteVertex, texcoord),
				D3D11_INPUT_PER_VERTEX_DATA, 0 },
		};
		ThrowIfFailed(device->CreateInputLayout(elements,
			static_cast<UINT>(std::size(elements)), sprite_vertex_shader,
			sizeof(sprite_vertex_shader),
			this->input_layout.ReleaseAndGetAddressOf()),
			"The sprite input layout could not be created");

		// PREMULTIPLIED ALPHA: the source factor is ONE and not SRC_ALPHA.
		// RenderPixelTests calls this the term most likely to be got wrong,
		// because both answers look plausible and every opaque sprite renders
		// identically either way. It is four lines here and it is the whole
		// difference.
		D3D11_BLEND_DESC blend_description = {};
		blend_description.RenderTarget[0].BlendEnable = TRUE;
		blend_description.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
		blend_description.RenderTarget[0].DestBlend =
			D3D11_BLEND_INV_SRC_ALPHA;
		blend_description.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
		blend_description.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
		blend_description.RenderTarget[0].DestBlendAlpha =
			D3D11_BLEND_INV_SRC_ALPHA;
		blend_description.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
		blend_description.RenderTarget[0].RenderTargetWriteMask =
			D3D11_COLOR_WRITE_ENABLE_ALL;
		ThrowIfFailed(device->CreateBlendState(&blend_description,
			this->blend.ReleaseAndGetAddressOf()),
			"The sprite blend state could not be created");

		// No depth, because there is no depth buffer to test against.
		D3D11_DEPTH_STENCIL_DESC depth_description = {};
		depth_description.DepthEnable = FALSE;
		depth_description.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
		depth_description.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
		depth_description.StencilEnable = FALSE;
		ThrowIfFailed(device->CreateDepthStencilState(&depth_description,
			this->depth.ReleaseAndGetAddressOf()),
			"The sprite depth state could not be created");

		// NO CULLING. A sprite is a quad whose winding never changes: a flip
		// mirrors the texture coordinates and leaves the corners where they
		// were (sprite_geometry.cpp), so there is no back face to find. Culling
		// nothing is one fewer thing for the other backends to match, and one
		// fewer way for a quad to vanish.
		D3D11_RASTERIZER_DESC rasterizer_description = {};
		rasterizer_description.FillMode = D3D11_FILL_SOLID;
		rasterizer_description.CullMode = D3D11_CULL_NONE;
		rasterizer_description.DepthClipEnable = TRUE;
		rasterizer_description.ScissorEnable = TRUE;
		rasterizer_description.MultisampleEnable = TRUE;
		ThrowIfFailed(device->CreateRasterizerState(&rasterizer_description,
			this->rasterizer.ReleaseAndGetAddressOf()),
			"The sprite rasterizer state could not be created");

		// Clamped, so a source rectangle at the edge of an atlas cannot bleed
		// the far side of it into a sprite - which is what a sheet is full of.
		D3D11_SAMPLER_DESC sampler_description = {};
		sampler_description.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
		sampler_description.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
		sampler_description.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
		sampler_description.MaxAnisotropy = 1;
		sampler_description.ComparisonFunc = D3D11_COMPARISON_NEVER;

		// LEVEL ZERO, ALWAYS, and this line is the whole of the term on this
		// backend. D3D11_FLOAT32_MAX would sample whatever chain the texture
		// carries, while the GL backend's min filters are GL_NEAREST and
		// GL_LINEAR, the non-mipmap ones, which answer level zero. Without
		// this line the two would agree only while no texture carries a second
		// level - agreement by content, which stops the first time somebody
		// authors a chain and stops silently.
		//
		// The seam decides it this way round because the alternative hands a
		// which-texel decision to the rasteriser: a mip level is chosen per
		// pixel from screen-space derivatives, both APIs allow an
		// implementation to approximate that, and nothing this engine does
		// would decide it. renderer.h's closing section says NOTHING A BACKEND
		// DOES DECIDES WHERE A PIXEL GOES, and which texel is the same
		// sentence. Chains are still read and still uploaded; they are not
		// sampled from.
		sampler_description.MinLOD = 0.0f;
		sampler_description.MaxLOD = 0.0f;

		sampler_description.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
		ThrowIfFailed(device->CreateSamplerState(&sampler_description,
			this->point_sampler.ReleaseAndGetAddressOf()),
			"The point sampler could not be created");

		sampler_description.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
		ThrowIfFailed(device->CreateSamplerState(&sampler_description,
			this->linear_sampler.ReleaseAndGetAddressOf()),
			"The linear sampler could not be created");

		// The index buffer, which is the same for every sprite there will ever
		// be: two triangles over four corners, immutable, filled once.
		const std::vector<unsigned short> index_data =
			quad_indices(DrawList::View::max_batch_sprites);

		D3D11_BUFFER_DESC index_description = {};
		index_description.ByteWidth = static_cast<UINT>(index_data.size() *
			sizeof(unsigned short));
		index_description.Usage = D3D11_USAGE_IMMUTABLE;
		index_description.BindFlags = D3D11_BIND_INDEX_BUFFER;

		D3D11_SUBRESOURCE_DATA index_initial = {};
		index_initial.pSysMem = index_data.data();
		ThrowIfFailed(device->CreateBuffer(&index_description, &index_initial,
			this->indices.ReleaseAndGetAddressOf()),
			"The sprite index buffer could not be created");

		// A context belongs to the device that made it, so both are remade
		// here together - and the View objects themselves are not, because a
		// DrawList a caller is holding must keep pointing at the same view.
		//
		// The context is created beside the buffers that record into it, which
		// is the whole point of it living here. A pool owned by DeviceResources
		// and borrowed by index would need an ordering rule spanning two classes
		// - rebuild the pool after the device and before OnDeviceRestored - with
		// nowhere to write it down. There is no ordering to state.
		//
		// ReleaseAndGetAddressOf, not GetAddressOf: this function can run
		// twice over the same views for one device loss, because
		// CreateWindowSizeDependentResources can re-enter HandleDeviceLost
		// whose inner OnDeviceRestored has already been through here. The
		// releasing form makes the second pass free the first pass's context
		// instead of leaking one per view.
		D3D11_BUFFER_DESC vertex_description = {};
		vertex_description.ByteWidth = static_cast<UINT>(
			static_cast<size_t>(DrawList::View::max_batch_sprites) *
			vertices_per_sprite * sizeof(SpriteVertex));
		vertex_description.Usage = D3D11_USAGE_DYNAMIC;
		vertex_description.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		vertex_description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

		D3D11_BUFFER_DESC transform_description = {};
		transform_description.ByteWidth = sizeof(PixelsToClip);
		transform_description.Usage = D3D11_USAGE_DYNAMIC;
		transform_description.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		transform_description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

		for (std::unique_ptr<DrawList::View>& view_ptr : this->views)
		{
			DrawList::View& view = *view_ptr;
			view.owner = this;
			ThrowIfFailed(device->CreateDeferredContext(0,
				view.context.ReleaseAndGetAddressOf()),
				"A view's deferred context could not be created");
			ThrowIfFailed(device->CreateBuffer(&vertex_description, nullptr,
				view.vertices.ReleaseAndGetAddressOf()),
				"A view's vertex buffer could not be created");
			ThrowIfFailed(device->CreateBuffer(&transform_description, nullptr,
				view.transform.ReleaseAndGetAddressOf()),
				"A view's transform buffer could not be created");
			view.reset();
		}
	}

	void Renderer::Impl::release_device_dependent_resources()
	{
		this->device_info = {};
		this->texture_limit.reset();
		this->frame_begun = false;
		this->frame_submitted = false;

		for (std::unique_ptr<DrawList::View>& view : this->views)
		{
			view->vertices.Reset();
			view->transform.Reset();
			view->context.Reset();
			view->reset();
		}

		this->indices.Reset();
		this->vertex_shader.Reset();
		this->pixel_shader.Reset();
		this->input_layout.Reset();
		this->blend.Reset();
		this->depth.Reset();
		this->rasterizer.Reset();
		this->point_sampler.Reset();
		this->linear_sampler.Reset();

		this->post_vertex_shader.Reset();
		this->post_identity_shader.Reset();
		this->post_crt_shader.Reset();
		this->material_shaders.clear();
		this->post_constants.Reset();
		this->scene_view.Reset();
		this->scene_target.Reset();
		this->scene_texture.Reset();
	}

	void Renderer::Impl::OnDeviceLost()
	{
		this->release_device_dependent_resources();
		if (this->notify != nullptr)
		{
			this->notify->on_device_lost();
		}
	}

	void Renderer::Impl::OnDeviceRestored()
	{
		this->texture_limit.reset();
		this->create_device_dependent_resources();
		this->create_scene_target();
		this->device_info = selected_device(
			this->device_resources.GetD3DDevice(), this->vsync);
		this->texture_limit = texture_limit_for_feature_level(
			this->device_resources.GetD3DDevice()->GetFeatureLevel());

		if (this->notify != nullptr)
		{
			this->notify->on_device_restored();
		}
	}

	void Renderer::Impl::create_scene_target()
	{
		this->scene_view.Reset();
		this->scene_target.Reset();
		this->scene_texture.Reset();

		if (this->post_effects.empty() || !this->has_device())
		{
			return;
		}

		// The back buffer's own size, read from the screen viewport rather than
		// from what the shell last said, for the reason back_buffer_size() gives.
		const D3D11_VIEWPORT viewport = this->device_resources.GetScreenViewport();
		if (viewport.Width <= 0.0f || viewport.Height <= 0.0f)
		{
			return;
		}

		// THE BACK BUFFER'S FORMAT, so the identity material writes back the
		// byte it read and every golden survives the redirect.
		D3D11_TEXTURE2D_DESC description = {};
		description.Width = static_cast<UINT>(viewport.Width);
		description.Height = static_cast<UINT>(viewport.Height);
		description.MipLevels = 1;
		description.ArraySize = 1;
		description.Format = back_buffer_format;
		description.SampleDesc.Count = 1;
		description.Usage = D3D11_USAGE_DEFAULT;
		description.BindFlags =
			D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

		ID3D11Device1* device = this->device_resources.GetD3DDevice();
		ThrowIfFailed(device->CreateTexture2D(&description, nullptr,
			this->scene_texture.ReleaseAndGetAddressOf()),
			"The post stage's scene target could not be created");
		ThrowIfFailed(device->CreateRenderTargetView(this->scene_texture.Get(),
			nullptr, this->scene_target.ReleaseAndGetAddressOf()),
			"The post stage's scene target view could not be created");
		ThrowIfFailed(device->CreateShaderResourceView(
			this->scene_texture.Get(), nullptr,
			this->scene_view.ReleaseAndGetAddressOf()),
			"The post stage's scene texture view could not be created");
	}

	ID3D11RenderTargetView* Renderer::Impl::view_target(int index)
	{
		const bool overlay = this->overlay_start >= 0 &&
			index >= this->overlay_start;
		if (overlay || this->scene_target == nullptr)
		{
			return this->device_resources.GetRenderTargetView();
		}
		return this->scene_target.Get();
	}

	void Renderer::Impl::draw_post(ID3D11DeviceContext1* immediate)
	{
		const D3D11_VIEWPORT viewport = this->device_resources.GetScreenViewport();

		// One material a chain until multi-pass chains exist
		// (docs/effects.md#13), so the chain's one effect is the pass.
		const PostEffect effect = this->post_effects.front();
		const PostValues& values = this->materials.has_selection()
			? this->materials.values()
			: this->post_values[static_cast<size_t>(effect)];
		// Direct3D stores every target top row first: no flip.
		const PostFrameConstants constants = pack_post_frame_constants(
			viewport.Width, viewport.Height,
			viewport.Width, viewport.Height,
			false, values);

		// A CRT WITH EVERY TERM OFF DRAWS IDENTITY IN ITS PLACE. The views
		// have already drawn into the scene, so the pass cannot be skipped,
		// and resampling through the CRT's arithmetic is not exact on every
		// device (docs/effects.md#7).
		ID3D11PixelShader* material_shader = this->post_identity_shader.Get();
		if (this->materials.has_selection())
		{
			material_shader = this->material_shaders[static_cast<std::size_t>(
				this->materials.selected().index())].Get();
		}
		else if (effective_post_effect(effect, values) == PostEffect::crt)
		{
			material_shader = this->post_crt_shader.Get();
		}

		D3D11_MAPPED_SUBRESOURCE mapped = {};
		ThrowIfFailed(immediate->Map(this->post_constants.Get(), 0,
			D3D11_MAP_WRITE_DISCARD, 0, &mapped),
			"The post constant buffer could not be mapped");
		std::memcpy(mapped.pData, &constants, sizeof(constants));
		immediate->Unmap(this->post_constants.Get(), 0);

		// EVERYTHING IS SET, because ExecuteCommandList(..., FALSE) leaves the
		// immediate context in its default state after each view's list.
		ID3D11RenderTargetView* back_buffer =
			this->device_resources.GetRenderTargetView();
		ID3D11Buffer* constant_buffer = this->post_constants.Get();
		ID3D11ShaderResourceView* scene = this->scene_view.Get();
		ID3D11SamplerState* samplers[2] = {
			this->point_sampler.Get(), this->linear_sampler.Get() };

		immediate->OMSetRenderTargets(1, &back_buffer, nullptr);
		immediate->RSSetViewports(1, &viewport);
		const D3D11_RECT post_scissor = { 0, 0,
			static_cast<LONG>(viewport.Width),
			static_cast<LONG>(viewport.Height) };
		immediate->RSSetScissorRects(1, &post_scissor);
		immediate->RSSetState(this->rasterizer.Get());
		immediate->IASetInputLayout(nullptr);
		immediate->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		immediate->VSSetShader(this->post_vertex_shader.Get(), nullptr, 0);
		immediate->VSSetConstantBuffers(0, 1, &constant_buffer);
		immediate->PSSetShader(material_shader, nullptr, 0);
		immediate->PSSetConstantBuffers(0, 1, &constant_buffer);
		immediate->PSSetShaderResources(0, 1, &scene);
		immediate->PSSetSamplers(0, 2, samplers);
		// A FULL-SCREEN PASS REPLACES; only draw lists blend (docs/effects.md).
		immediate->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFFu);
		immediate->OMSetDepthStencilState(this->depth.Get(), 0);

		immediate->Draw(3, 0);

		// Unbound before the scene is a render target again next frame, which
		// would otherwise null this binding with a debug-layer warning.
		ID3D11ShaderResourceView* none = nullptr;
		immediate->PSSetShaderResources(0, 1, &none);
	}

	// --- Renderer ------------------------------------------------------------

	Renderer::Renderer() : impl_(std::make_unique<Impl>())
	{

	}

	Renderer::~Renderer() = default;
	Renderer::Renderer(Renderer&&) noexcept = default;
	Renderer& Renderer::operator=(Renderer&&) noexcept = default;

	void Renderer::create_device(void* native_window, int width, int height,
		int view_capacity)
	{
		check_view_capacity(view_capacity);
		const HWND window = static_cast<HWND>(native_window);
		if (!IsWindow(window))
		{
			throw std::invalid_argument("create_device requires a valid Win32 window handle");
		}
		this->impl_->texture_limit.reset();

		try
		{
			this->impl_->device_resources.SetWindow(window, width, height);
			this->impl_->device_resources.CreateDeviceResources(true);

			this->impl_->views.clear();
			this->impl_->views.reserve(static_cast<size_t>(view_capacity));
			for (int i = 0; i < view_capacity; i++)
			{
				this->impl_->views.push_back(std::make_unique<DrawList::View>());
			}

			this->impl_->create_device_dependent_resources();
			this->impl_->device_resources.CreateWindowSizeDependentResources();
			this->impl_->create_scene_target();
			this->impl_->device_info = selected_device(
				this->impl_->device_resources.GetD3DDevice(), this->impl_->vsync);
			this->impl_->texture_limit = texture_limit_for_feature_level(
				this->impl_->device_resources.GetD3DDevice()->GetFeatureLevel());
		}
		catch (...)
		{
			this->impl_->release_device_dependent_resources();
			this->impl_->views.clear();
			this->impl_->device_info = {};
			this->impl_->texture_limit.reset();
			DeviceResources fresh(back_buffer_format);
			fresh.RegisterDeviceNotify(this->impl_.get());
			this->impl_->device_resources = std::move(fresh);
			throw;
		}
	}

	const RenderDeviceInfo& Renderer::device_info() const
	{
		check_device_created(!this->impl_->device_info.backend.empty());
		return this->impl_->device_info;
	}

	std::optional<std::uint32_t> Renderer::texture_dimension_limit() const
	{
		return this->impl_->texture_limit;
	}

	void Renderer::set_vsync(bool vsync)
	{
		this->impl_->vsync = vsync;
	}

	bool Renderer::vsync() const
	{
		return this->impl_->vsync;
	}

	bool Renderer::window_size_changed(int width, int height)
	{
		Impl& impl = *this->impl_;

		// BEFORE THERE IS A DEVICE THERE IS NOTHING TO REBUILD, and the seam
		// says the answer is false (renderer.h). Reached by a shell that gets a
		// WM_SIZE between creating its window and creating its device, which is
		// an ordering Win32 allows and nothing here forbids -
		// tests/render/renderer_seam_tests.cpp holds all five backends to it.
		if (!impl.has_device())
		{
			return false;
		}

		// ASKED BEFORE ANYTHING IS THROWN AWAY, because most calls to this
		// change nothing and a frame is not worth losing to one of them.
		// Application::on_window_moved calls this with the size it already
		// has on every move of the window outside a drag; inside one,
		// app/win32/window.cpp gates WM_MOVE the way it gates WM_SIZE, because
		// that argument is a swap chain's size here and the live client rect on
		// the GL backend. The comparison is the one WindowSizeChanged makes
		// itself; it is repeated here rather than added to that file, which is
		// Microsoft's and carried with its own naming (NOTICE).
		const RECT size = impl.device_resources.GetOutputSize();
		if (static_cast<long>(width) == size.right - size.left &&
			static_cast<long>(height) == size.bottom - size.top)
		{
			return false;
		}

		// A FRAME IN PROGRESS IS RESTARTED, NOT REFUSED (renderer.h), and this
		// is the backend that has to work for it. Every bound view holds this
		// frame's render target view in its deferred context, and DXGI will
		// not resize a swap chain while anything still references its buffers:
		// ResizeBuffers answers DXGI_ERROR_INVALID_CALL, and the throw comes out
		// of a window message, which the shell can only answer by closing the
		// window. So the recordings go first, which is also what releases the
		// reference.
		//
		// discard() rather than finish(): what these contexts hold was drawn
		// against a buffer that is about to stop existing, so there is nothing
		// worth executing and no command list worth owning.
		//
		// AND WHETHER THERE IS A FRAME IS A THING THE FRAME SAYS, not a thing
		// the views are asked. Asking the views - `restart || view.bound` - gets
		// it wrong between begin_frame and the first set_view_count, where no
		// view is bound: a resize arriving there rebuilds the buffer and then
		// leaves it to be drawn into without the clear below. Impl::frame_begun
		// is the interval renderer.h actually names.
		const bool restart = impl.frame_begun;
		impl.frame_begun = false;

		const int capacity = static_cast<int>(impl.views.size());
		for (int i = 0; i < capacity; i++)
		{
			DrawList::View& view = *impl.views[static_cast<size_t>(i)];
			view.discard();
			view.reset();
		}

		const bool rebuilt =
			impl.device_resources.WindowSizeChanged(width, height);

		if (rebuilt)
		{
			// The scene follows the back buffer's size.
			impl.create_scene_target();
		}

		if (rebuilt && restart)
		{
			impl.frame_begun = true;
			// Cleared and rebound against the buffer that now exists, so a
			// DrawList the caller is still holding draws into this frame
			// instead of into a view with no target bound at all.
			DeviceResources& device = impl.device_resources;
			ID3D11DeviceContext1* context = device.GetD3DDeviceContext();
			ID3D11RenderTargetView* render_target =
				device.GetRenderTargetView();
			const D3D11_VIEWPORT viewport = device.GetScreenViewport();

			context->ClearRenderTargetView(render_target, clear_colour);
			if (impl.scene_target != nullptr)
			{
				context->ClearRenderTargetView(impl.scene_target.Get(),
					clear_colour);
			}
			context->OMSetRenderTargets(1, &render_target, nullptr);
			context->RSSetViewports(1, &viewport);

			// None of them when the frame has not said how many it has yet,
			// which leaves the clear above as the whole of the restart - and
			// that is exactly what the frame is owed at that point.
			for (int i = 0; i < impl.view_count; i++)
			{
				impl.views[static_cast<size_t>(i)]->bind(impl.view_target(i),
					viewport);
			}
		}

		return rebuilt;
	}

	void Renderer::set_device_notify(DeviceNotify* device_notify)
	{
		this->impl_->notify = device_notify;
	}

	void Renderer::set_resources(const RenderResources* resources)
	{
		this->impl_->resources = resources;
	}

	void Renderer::begin_frame()
	{
		DeviceResources& device = this->impl_->device_resources;

		ID3D11DeviceContext1* context = device.GetD3DDeviceContext();
		ID3D11RenderTargetView* render_target = device.GetRenderTargetView();
		const D3D11_VIEWPORT viewport = device.GetScreenViewport();

		// WITH A CHAIN, BOTH ARE CLEARED: the scene because the views draw into
		// it, and the back buffer so that a frame begun and never submitted
		// presents black rather than the last frame's post output
		// (docs/effects.md#4).
		context->ClearRenderTargetView(render_target, clear_colour);
		if (this->impl_->scene_target != nullptr)
		{
			context->ClearRenderTargetView(this->impl_->scene_target.Get(),
				clear_colour);
		}
		context->OMSetRenderTargets(1, &render_target, nullptr);
		context->RSSetViewports(1, &viewport);
		this->impl_->overlay_start = -1;

		// Every view records into its own deferred context, so each needs the
		// same target and viewport bound before it is drawn into - and needs it
		// again every frame, because submit() finishes each command list without
		// restoring the context state.
		//
		// THE BINDING IS NOT DONE HERE. Binding is two commands recorded into a
		// deferred context, which holds them until FinishCommandList takes them
		// away, so a view bound and never finished accumulates them (see
		// DrawList::View::bound). Nothing below this line binds anything;
		// set_view_count binds the views the frame actually has, which is the
		// first moment anybody knows what they are.
		//
		// IT DOES DRAIN, THOUGH, AND ONLY THIS BACKEND HAS ANYTHING TO DRAIN.
		// "begin_frame resets every view's recording" (renderer.h) has to mean
		// the same thing on all five, and on three of the other four a recording
		// is a vector that reset() empties. Here it is a deferred context, and the
		// commands in one outlive any flag this loop clears: without the drain, a
		// frame begun, drawn into and never submitted leaves its flushed geometry
		// where the next frame's ExecuteCommandList finds it at the head of the
		// list, drawn over the top of the clear above. discard() is a
		// no-op on every view submit() already finished, which is every view on
		// every normal frame.
		for (std::unique_ptr<DrawList::View>& view : this->impl_->views)
		{
			view->discard();
			view->reset();
		}

		this->impl_->view_count = 0;

		// AND THE FRAME IS OPEN FROM HERE UNTIL end_frame, which is what a
		// resize arriving before the first set_view_count needs to be told.
		// The views cannot say it - none of them is bound yet - and the clear
		// at the top of this function is already this frame's. See
		// Renderer::window_size_changed.
		this->impl_->frame_begun = true;
		this->impl_->frame_submitted = false;
	}

	void Renderer::end_frame()
	{
		// Cleared before the present rather than after it, because Present is
		// where a device loss surfaces and what it does about one is rebuild
		// every resource this frame was drawn with. There is nothing left to
		// restart by then.
		this->impl_->frame_begun = false;

		const UINT interval = this->impl_->vsync ? 1u : 0u;
		if (!this->impl_->device_info.backend.empty())
		{
			this->impl_->device_info.requested_swap_interval =
				static_cast<int>(interval);
		}
		this->impl_->device_resources.Present(interval);
	}

	void Renderer::set_view_count(int count)
	{
		check_view_count(count, this->impl_->view_count,
			this->impl_->views);

		this->impl_->view_count = count;

		// Bind what the frame is going to draw into, and nothing else. Views
		// already bound this frame are left alone, so declaring the count twice
		// is free and does not overwrite a viewport set_viewport has since
		// chosen. See DrawList::View::bound.
		DeviceResources& device = this->impl_->device_resources;
		const D3D11_VIEWPORT viewport = device.GetScreenViewport();

		for (int i = 0; i < count; i++)
		{
			this->impl_->views[static_cast<size_t>(i)]->bind(
				this->impl_->view_target(i), viewport);
		}
	}

	MaterialHandle Renderer::add_material(const MaterialSource& source)
	{
		Impl& impl = *this->impl_;
		const MaterialHandle handle = impl.materials.add(source,
			MaterialKind::d3d11, impl.has_device(), impl.frame_begun);
		try
		{
			Microsoft::WRL::ComPtr<ID3D11PixelShader> shader;
			const std::string what = "The post material '" +
				std::string(source.name) + "' could not be created";
			ThrowIfFailed(impl.device_resources.GetD3DDevice()->CreatePixelShader(
				source.bytes.data(), source.bytes.size(), nullptr,
				shader.GetAddressOf()), what.c_str());
			impl.material_shaders.push_back(std::move(shader));
		}
		catch (...)
		{
			impl.materials.remove_last();
			throw;
		}
		return handle;
	}

	void Renderer::set_post_material(MaterialHandle material)
	{
		std::vector<PostEffect> chain{ PostEffect::identity };
		this->impl_->materials.select(material, this->impl_->frame_begun);
		this->impl_->post_effects.swap(chain);
		this->impl_->create_scene_target();
	}

	void Renderer::set_post_values(MaterialHandle material,
		const PostValues& values)
	{
		this->impl_->materials.set_values(material, values);
	}

	void Renderer::set_post_effects(std::span<const PostEffect> effects)
	{
		check_post_chain(effects, this->impl_->frame_begun);

		this->impl_->post_effects.assign(effects.begin(), effects.end());
		this->impl_->materials.clear_selection();
		this->impl_->create_scene_target();
	}

	void Renderer::set_post_values(PostEffect effect, const PostValues& values)
	{
		check_post_values_for_builtin(this->impl_->materials.has_selection());
		check_post_values(this->impl_->post_effects, effect, values);
		this->impl_->post_values[static_cast<size_t>(effect)] = values;
	}

	void Renderer::begin_overlay()
	{
		Impl& impl = *this->impl_;
		check_begin_overlay(impl.frame_begun, impl.overlay_start,
			impl.view_count, static_cast<int>(impl.views.size()));
		const int overlay = impl.view_count;

		// A VIEW BOUND EARLIER THIS FRAME, AND THEN DROPPED BY A LOWERED
		// COUNT, STILL HOLDS THE SCENE TARGET IN ITS CONTEXT - and so may
		// every view above it. All of them are drained, so whichever the frame
		// declares from here on binds the back buffer instead of being skipped
		// as already bound.
		const int capacity = static_cast<int>(impl.views.size());
		for (int i = overlay; i < capacity; i++)
		{
			DrawList::View& view = *impl.views[static_cast<size_t>(i)];
			view.discard();
			view.reset();
		}

		impl.overlay_start = overlay;
		this->set_view_count(overlay + 1);
	}

	int Renderer::view_count() const
	{
		return this->impl_->view_count;
	}

	DrawList Renderer::view(int index) const
	{
		check_view_index(index, this->impl_->view_count);
		return DrawList(this->impl_->views[static_cast<size_t>(index)].get());
	}

	void Renderer::set_view_target(int index, TextureHandle target)
	{
		Impl& impl = *this->impl_;
		check_view_target_call(impl.frame_begun, impl.frame_submitted, index,
			impl.view_count,
			index >= 0 && index < impl.view_count &&
				impl.views[static_cast<size_t>(index)]->touched);

		DrawList::View& view = *impl.views[static_cast<size_t>(index)];
		if (!target.valid())
		{
			view.discard();
			view.clip_rect.reset();
			view.target_handle = TextureHandle();
			view.target_srv = nullptr;
			const D3D11_VIEWPORT screen_viewport =
				impl.device_resources.GetScreenViewport();
			view.bind(impl.view_target(index), screen_viewport);
			return;
		}
		if (impl.resources == nullptr)
		{
			throw std::logic_error(
				"Renderer::set_view_target - no RenderResources attached.");
		}
		const D3D11Texture* resolved = impl.resources->impl()->texture(target);
		if (!resolved->is_render_target())
		{
			throw std::invalid_argument(
				"Renderer::set_view_target - handle does not name a render target.");
		}

		view.discard();
		view.clip_rect.reset();
		view.target_handle = target;
		view.target_srv = resolved->view();
		const Vector2I size = resolved->texel_size();
		const D3D11_VIEWPORT target_viewport = to_d3d_viewport(
			Viewport(0.0f, 0.0f, static_cast<float>(size.x),
				static_cast<float>(size.y)));
		view.bind(resolved->render_target(), target_viewport);
	}

	TextureHandle Renderer::view_target(int index) const
	{
		check_view_index(index, this->impl_->view_count,
			"Renderer::view_target");
		return this->impl_->views[static_cast<size_t>(index)]->target_handle;
	}

	void Renderer::submit()
	{
		// ONCE PER FRAME, AND A SECOND CALL ADDS NOTHING (renderer.h). Cleared
		// by begin_frame, which is the only thing that starts a frame.
		if (this->impl_->frame_submitted)
		{
			return;
		}
		this->impl_->frame_submitted = true;

		ID3D11DeviceContext1* immediate =
			this->impl_->device_resources.GetD3DDeviceContext();

		// Record, finish, execute, release, in view order - the only ordering
		// guarantee the seam makes.
		//
		// EVERY BOUND VIEW IS FINISHED; ONLY THE DECLARED ONES ARE EXECUTED,
		// and the two sets are not always the same one. Lowering the view count
		// past a view that was bound and not drawn into is legal - set_view_count
		// rejects only the ones that were drawn into - and that view's context
		// is holding the bind. Finishing without executing is how a context is
		// drained; skipping it is how commands accumulate for the life of the
		// process.
		//
		// WITH A CHAIN, THE POST PASS RUNS BETWEEN THE LAST PROCESSED VIEW AND
		// THE FIRST OVERLAY ONE - or after every view, with no overlay - and
		// runs even when no view was declared, so the frame presents the chain
		// over a black scene rather than whatever the back buffer held.
		Impl& impl = *this->impl_;
		const bool chain = impl.scene_target != nullptr;
		const int post_at = impl.overlay_start >= 0
			? impl.overlay_start
			: impl.view_count;
		bool post_drawn = false;

		const int capacity = static_cast<int>(impl.views.size());
		std::vector<TextureHandle> cleared_targets;
		for (int i = 0; i < capacity; i++)
		{
			if (chain && !post_drawn && i == post_at)
			{
				impl.draw_post(immediate);
				post_drawn = true;
			}

			DrawList::View& view = *impl.views[static_cast<size_t>(i)];
			if (!view.bound)
			{
				continue;
			}

			Microsoft::WRL::ComPtr<ID3D11CommandList> commands = view.finish();
			if (i < impl.view_count)
			{
				if (view.target_handle.valid() && impl.resources != nullptr)
				{
					const bool already_cleared = std::find(
						cleared_targets.begin(), cleared_targets.end(),
						view.target_handle) != cleared_targets.end();
					if (!already_cleared)
					{
						const D3D11Texture* target =
							impl.resources->impl()->texture(view.target_handle);
						if (target != nullptr && target->is_render_target())
						{
							const float transparent[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
							immediate->ClearRenderTargetView(
								target->render_target(), transparent);
							cleared_targets.push_back(view.target_handle);
						}
					}
				}
				immediate->ExecuteCommandList(commands.Get(), FALSE);
			}
		}

		if (chain && !post_drawn)
		{
			impl.draw_post(immediate);
		}
	}

	Vector2F Renderer::back_buffer_size() const
	{
		if (!this->impl_->has_device())
		{
			return { 0.0f, 0.0f };
		}
		const D3D11_VIEWPORT viewport =
			this->impl_->device_resources.GetScreenViewport();
		return { viewport.Width, viewport.Height };
	}

	void Renderer::read_back_buffer(std::vector<unsigned char>& pixels)
	{
		DeviceResources& device = this->impl_->device_resources;
		if (!this->impl_->has_device() || device.GetRenderTargetView() == nullptr)
		{
			throw std::logic_error(
				"Renderer::read_back_buffer requires an initialized device and back buffer.");
		}

		// Through the view rather than a GetRenderTarget() accessor, because
		// the view is what the seam already needs and one reader does not
		// justify widening the wrapper's surface.
		Microsoft::WRL::ComPtr<ID3D11Resource> resource;
		device.GetRenderTargetView()->GetResource(resource.GetAddressOf());

		Microsoft::WRL::ComPtr<ID3D11Texture2D> back_buffer;
		ThrowIfFailed(resource.As(&back_buffer),
			"The back buffer is not a 2D texture");

		// A staging copy, because the back buffer is not CPU-readable. Made per
		// call and thrown away: this is not a frame-path function and a cached
		// staging texture would be one more thing to remake on a device loss.
		D3D11_TEXTURE2D_DESC description = {};
		back_buffer->GetDesc(&description);
		description.Usage = D3D11_USAGE_STAGING;
		description.BindFlags = 0;
		description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
		description.MiscFlags = 0;

		Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
		ThrowIfFailed(device.GetD3DDevice()->CreateTexture2D(&description,
			nullptr, staging.ReleaseAndGetAddressOf()),
			"The read-back staging texture could not be created");

		const size_t width = static_cast<size_t>(description.Width);
		const size_t height = static_cast<size_t>(description.Height);
		pixels.resize(width * height * 4);

		ID3D11DeviceContext1* context = device.GetD3DDeviceContext();
		context->CopyResource(staging.Get(), back_buffer.Get());

		D3D11_MAPPED_SUBRESOURCE mapped = {};
		ThrowIfFailed(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0,
			&mapped),
			"The read-back staging texture could not be mapped");

		// Row pitch is the driver's, not width * 4, so the rows are walked
		// rather than the buffer memcpy'd. B and R swap on the way out: the
		// back buffer is B8G8R8A8 and the seam promises RGBA.
		static_assert(back_buffer_format == DXGI_FORMAT_B8G8R8A8_UNORM,
			"read_back_buffer swaps B and R for a B8G8R8A8 back buffer");
		const unsigned char* source =
			static_cast<const unsigned char*>(mapped.pData);
		for (size_t y = 0; y < height; y++)
		{
			const unsigned char* row = source + y * mapped.RowPitch;
			for (size_t x = 0; x < width; x++)
			{
				unsigned char* out = pixels.data() + (y * width + x) * 4;
				out[0] = row[x * 4 + 2];
				out[1] = row[x * 4 + 1];
				out[2] = row[x * 4 + 0];
				out[3] = row[x * 4 + 3];
			}
		}

		context->Unmap(staging.Get(), 0);
	}

	// THE ONE BACKEND THAT FORWARDS THEM, and therefore the one that has
	// anything to be null. ID3DUserDefinedAnnotation is made with the device,
	// so before create_device there is no object to forward to. renderer.h
	// makes markers advisory and legal before there is a device, so these
	// return early without one, as the other four discard the call; and
	// tests/render/renderer_seam_tests.cpp is what holds all five to it.
	void Renderer::begin_marker(const wchar_t* name)
	{
		if (!this->impl_->has_device())
		{
			return;
		}
		this->impl_->device_resources.PIXBeginEvent(name);
	}

	void Renderer::end_marker()
	{
		if (!this->impl_->has_device())
		{
			return;
		}
		this->impl_->device_resources.PIXEndEvent();
	}

	void Renderer::set_marker(const wchar_t* name)
	{
		if (!this->impl_->has_device())
		{
			return;
		}
		this->impl_->device_resources.PIXSetMarker(name);
	}
}
