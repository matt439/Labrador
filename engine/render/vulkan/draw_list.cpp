#include "engine/render/vulkan/backend.h"

#include "engine/math/rectanglef.h"
#include "engine/math/rectanglei.h"
#include "engine/math/vector2f.h"
#include "engine/render/font.h"
#include "engine/render/sprite_geometry.h"
#include "engine/render/sprite_vertex.h"

#include <stdexcept>
#include <tuple>

namespace labrador
{
	namespace
	{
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
	}

	// --- DrawList::View ------------------------------------------------------

	void DrawList::View::draw(const VulkanTexture& texture,
		const SpriteVertex* corners)
	{
		this->record(&texture, corners);
	}

	void DrawList::View::draw_triangle(const VulkanTexture& texture,
		const SpriteVertex* triangle)
	{
		this->record_triangle(&texture, triangle);
	}

	// --- DrawList ------------------------------------------------------------

	void DrawList::set_viewport(const Viewport& viewport)
	{
		if (this->view_->viewport == viewport)
		{
			return;
		}
		// Recorded rather than applied. vkCmdSetViewport is a call on a command
		// buffer this thread does not own, and everything already recorded
		// belongs to the old viewport - so the run closes and the new one
		// carries the new pane, which submit() applies in order.
		this->view_->close_run();
		this->view_->viewport = viewport;
	}

	void DrawList::set_camera(const Camera& camera)
	{
		// No flush: the camera is applied to the geometry as each draw is
		// recorded, not by any state a run holds.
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

	void DrawList::set_clip_rect(const RectangleI& rect)
	{
		if (this->view_->clip_rect == rect)
		{
			return;
		}
		this->view_->close_run();
		this->view_->clip_rect = rect;
		++this->view_->stats.clip_changes;
	}

	void DrawList::clear_clip_rect()
	{
		if (!this->view_->clip_rect.has_value())
		{
			return;
		}
		this->view_->close_run();
		this->view_->clip_rect.reset();
		++this->view_->stats.clip_changes;
	}

	std::optional<RectangleI> DrawList::clip_rect() const
	{
		return this->view_->clip_rect;
	}

	void DrawList::set_filter(TextureFilter filter)
	{
		if (this->view_->filter == filter)
		{
			return;
		}
		this->view_->close_run();
		this->view_->filter = filter;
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
		// Orders nothing; engine/render/SEAM.md#6 says why it is a parameter.
		std::ignore = layer_depth;

		const RenderResources& resources = require_resources(*this->view_);
		const VulkanTexture& device_texture =
			*resources.impl()->texture(texture);
		if (this->view_->target_texture != nullptr &&
			this->view_->target_texture == &device_texture)
		{
			throw std::logic_error(
				"DrawList::draw_sprite - a view cannot sample the render target it is drawing into.");
		}

		const ResolvedTexture<const VulkanTexture&> resolved{
			device_texture, device_texture.size() };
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
		if (this->view_->owner == nullptr || this->view_->owner->resources == nullptr)
		{
			throw std::logic_error(
				"DrawList requires Renderer::set_resources to be set before drawing.");
		}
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
		if (this->view_->owner == nullptr || this->view_->owner->resources == nullptr)
		{
			throw std::logic_error(
				"DrawList requires Renderer::set_resources to be set before drawing.");
		}
		const VulkanTexture& white =
			*this->view_->owner->resources->impl()->texture(
				this->view_->owner->resources->white_texture());
		if (this->view_->target_texture != nullptr &&
			this->view_->target_texture == &white)
		{
			throw std::logic_error(
				"DrawList::draw_triangles - a view cannot sample the render target it is drawing into.");
		}
		record_triangles(*this->view_, white, vertices);
	}

	void DrawList::draw_polygon(std::span<const Vector2F> points,
		const Colour& colour)
	{
		if (points.size() < 3)
		{
			return;
		}
		if (this->view_->owner == nullptr || this->view_->owner->resources == nullptr)
		{
			throw std::logic_error(
				"DrawList requires Renderer::set_resources to be set before drawing.");
		}
		const VulkanTexture& white =
			*this->view_->owner->resources->impl()->texture(
				this->view_->owner->resources->white_texture());
		if (this->view_->target_texture != nullptr &&
			this->view_->target_texture == &white)
		{
			throw std::logic_error(
				"DrawList::draw_polygon - a view cannot sample the render target it is drawing into.");
		}
		record_polygon(*this->view_, white, points, colour);
	}

	namespace
	{
		template <typename View, typename TextView>
		void draw_text_impl(View& view, FontHandle font,
			const TextView& text, const Vector2F& position, const Colour& tint,
			float scale, float rotation, const Vector2F& origin)
		{
			// The font is the seam's table and its atlas this folder's
			// (engine/render/render_resources.h).
			const RenderResources& resources = require_resources(view);
			const Font& the_font = *resources.font(font);
			const VulkanTexture& atlas =
				*resources.impl()->texture(the_font.atlas());
			if (view.target_texture != nullptr &&
				view.target_texture == &atlas)
			{
				throw std::logic_error(
					"DrawList::draw_text - a view cannot sample the render target it is drawing into.");
			}
			const ResolvedTexture<const VulkanTexture&> resolved{
				atlas, atlas.size() };
			record_text(view, the_font, resolved, text, position, tint, scale,
				rotation, origin);
		}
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
