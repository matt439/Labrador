#include "engine/render/sprite.h"

#include "engine/render/sprite_geometry.h"

#include <stdexcept>
#include <string>

namespace labrador
{
	namespace
	{
#if defined(_MSC_VER)
		// Prevent MSVC /LTCG from folding literal nullptr test calls across
		// the delegating Sprite constructor and emitting C4702.
		__declspec(noinline)
#endif
		RenderResources* require_resources(RenderResources* render_resources)
		{
			if (render_resources == nullptr)
			{
				throw std::invalid_argument(
					"Sprite requires a non-null RenderResources pointer.");
			}
			return render_resources;
		}
	}

	Sprite::Sprite(const std::string& texture_name,
		const Vector2F& position,
		RenderResources* render_resources,
		const Colour& colour,
		float scale,
		float rotation,
		const Vector2F& origin,
		SpriteFlip flip) :
		Sprite(require_resources(render_resources)->resolve_texture(texture_name),
			position, render_resources, colour, scale, rotation, origin, flip)
	{
	}

	Sprite::Sprite(TextureHandle texture,
		const Vector2F& position,
		RenderResources* render_resources,
		const Colour& colour,
		float scale,
		float rotation,
		const Vector2F& origin,
		SpriteFlip flip) :
		render_resources_(require_resources(render_resources)),
		texture_(texture),
		position_(position),
		scale_(scale),
		colour_(colour),
		rotation_(rotation),
		origin_(origin),
		flip_(flip)
	{
		const Vector2I texture_size = this->render_resources_->texture_size(texture);
		this->source_ = RectangleI(0, 0, texture_size.x, texture_size.y);
		this->size_ = Vector2F(
			static_cast<float>(texture_size.x) * scale,
			static_cast<float>(texture_size.y) * scale);
		this->refresh_bounds();
	}

	Sprite::Sprite(RenderResources::SheetFrame frame,
		const Vector2F& position,
		RenderResources* render_resources,
		const Colour& colour,
		float scale,
		float rotation,
		const Vector2F& origin,
		SpriteFlip flip) :
		render_resources_(require_resources(render_resources)),
		position_(position),
		scale_(scale),
		colour_(colour),
		rotation_(rotation),
		origin_(origin),
		flip_(flip)
	{
		this->set_frame(frame);
	}

	void Sprite::set_position(const Vector2F& position)
	{
		this->position_ = position;
		this->refresh_bounds();
	}

	void Sprite::set_size(const Vector2F& size)
	{
		this->size_ = size;
		this->refresh_bounds();
	}

	void Sprite::set_scale(float scale)
	{
		this->scale_ = scale;
		this->size_ = Vector2F(
			static_cast<float>(this->source_.width) * scale,
			static_cast<float>(this->source_.height) * scale);
		this->refresh_bounds();
	}

	void Sprite::set_source(const RectangleI& source)
	{
		this->source_ = source;
		this->refresh_bounds();
	}

	void Sprite::set_frame(RenderResources::SheetFrame frame)
	{
		const RenderResources* resources =
			require_resources(this->render_resources_);
		const SpriteSheet* sheet = resources->sprite_sheet(frame.sheet());
		const SpriteFrame& sprite_frame = sheet->sprite_frame(frame.frame());
		this->texture_ = sheet->texture();
		this->source_ = sprite_frame.source_rectangle();
		this->frame_origin_ = sprite_frame.origin();
		this->size_ = Vector2F(
			static_cast<float>(this->source_.width) * this->scale_,
			static_cast<float>(this->source_.height) * this->scale_);
		this->refresh_bounds();
	}

	void Sprite::set_colour(const Colour& colour)
	{
		this->colour_ = colour;
	}

	void Sprite::set_rotation(float rotation)
	{
		this->rotation_ = rotation;
		this->refresh_bounds();
	}

	void Sprite::set_origin(const Vector2F& origin)
	{
		this->origin_ = origin;
		this->refresh_bounds();
	}

	void Sprite::set_flip(SpriteFlip flip)
	{
		this->flip_ = flip;
	}

	void Sprite::update(float /*dt*/)
	{
	}

	void Sprite::draw(DrawList& draw_list) const
	{
		if (!this->texture_.valid())
		{
			return;
		}
		draw_list.draw_sprite(
			this->texture_,
			this->source_,
			RectangleF(this->position_, this->size_),
			this->colour_,
			this->rotation_,
			this->frame_origin_ + this->origin_,
			this->flip_,
			0.0f);
	}

	RectangleF Sprite::bounds() const
	{
		return this->bounds_;
	}

	RectangleF Sprite::cull_bounds(float units_per_pixel) const
	{
		const Vector2F padding = this->pixel_padding_ * units_per_pixel;
		return RectangleF(
			this->bounds_.x - padding.x,
			this->bounds_.y - padding.y,
			this->bounds_.width + padding.x * 2.0f,
			this->bounds_.height + padding.y * 2.0f);
	}

	void Sprite::refresh_bounds()
	{
		const Vector2F total_origin = this->frame_origin_ + this->origin_;
		const RectangleF destination(this->position_, this->size_);
		this->bounds_ = sprite_world_bounds(
			destination, this->source_, this->rotation_, total_origin);
		const RectangleF error = sprite_world_bounds(
			RectangleF::zero, this->source_, this->rotation_,
			total_origin, 1.0f);
		this->pixel_padding_ = Vector2F(-error.x, -error.y);
	}
}
