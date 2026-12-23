#pragma once

#include "engine/core/game_object.h"
#include "engine/math/rectanglef.h"
#include "engine/math/rectanglei.h"
#include "engine/math/vector2f.h"
#include "engine/render/colour.h"
#include "engine/render/render_resources.h"
#include "engine/render/renderer.h"

#include <string>

namespace labrador
{
	// A movable sprite in a scene, backed by either a standalone texture or a
	// sprite-sheet frame.
	//
	// Unlike Visual (which is immutable and requires a SpriteSheet), Sprite
	// works directly with a TextureHandle, a texture name or a resolved
	// SheetFrame and exposes position, size, scale, rotation, origin, colour,
	// flip and frame setters. Geometry bounds and per-pixel culling padding
	// are cached and refreshed on every geometry setter, keeping lookups and
	// trigonometry off Scene::draw()'s const culling path.
	class Sprite final : public GameObject
	{
	public:
		// Default-constructed Sprite holds no RenderResources or texture, draws
		// nothing, and throws std::invalid_argument from set_frame(). Assign a
		// constructed Sprite(...) before drawing or calling set_frame().
		Sprite() = default;

		// Resolves `texture_name` from `render_resources` (borrowed; must
		// outlive this Sprite) and sizes the sprite from the loaded texture's
		// pixel dimensions multiplied by `scale`. Throws std::invalid_argument
		// if `render_resources` is null, or std::out_of_range if the texture
		// is missing or released.
		Sprite(const std::string& texture_name,
			const Vector2F& position,
			RenderResources* render_resources,
			const Colour& colour = Colour::white,
			float scale = 1.0f,
			float rotation = 0.0f,
			const Vector2F& origin = Vector2F::zero,
			SpriteFlip flip = SpriteFlip::none);

		// Builds from an already-resolved TextureHandle and reads its texel
		// dimensions from `render_resources`.
		Sprite(TextureHandle texture,
			const Vector2F& position,
			RenderResources* render_resources,
			const Colour& colour = Colour::white,
			float scale = 1.0f,
			float rotation = 0.0f,
			const Vector2F& origin = Vector2F::zero,
			SpriteFlip flip = SpriteFlip::none);

		// Builds from an already-resolved sprite-sheet frame. Uses the frame's
		// texture, source rectangle and authored origin (added to `origin`).
		Sprite(RenderResources::SheetFrame frame,
			const Vector2F& position,
			RenderResources* render_resources,
			const Colour& colour = Colour::white,
			float scale = 1.0f,
			float rotation = 0.0f,
			const Vector2F& origin = Vector2F::zero,
			SpriteFlip flip = SpriteFlip::none);

		TextureHandle texture() const { return this->texture_; }
		const RectangleI& source() const { return this->source_; }
		const Vector2F& position() const { return this->position_; }
		const Vector2F& size() const { return this->size_; }
		float scale() const { return this->scale_; }
		const Colour& colour() const { return this->colour_; }
		float rotation() const { return this->rotation_; }
		const Vector2F& origin() const { return this->origin_; }
		SpriteFlip flip() const { return this->flip_; }

		void set_position(const Vector2F& position);
		void set_size(const Vector2F& size);
		void set_scale(float scale);
		void set_source(const RectangleI& source);
		void set_frame(RenderResources::SheetFrame frame);
		void set_colour(const Colour& colour);
		void set_rotation(float rotation);
		void set_origin(const Vector2F& origin);
		void set_flip(SpriteFlip flip);

		void update(float dt) override;
		void draw(DrawList& draw_list) const override;
		RectangleF bounds() const override;
		RectangleF cull_bounds(float units_per_pixel) const override;

	private:
		void refresh_bounds();

		RenderResources* render_resources_ = nullptr;
		TextureHandle texture_;
		RectangleI source_ = RectangleI::zero;
		Vector2F position_ = Vector2F::zero;
		Vector2F size_ = Vector2F::zero;
		float scale_ = 1.0f;
		Colour colour_ = Colour::white;
		float rotation_ = 0.0f;
		Vector2F frame_origin_ = Vector2F::zero;
		Vector2F origin_ = Vector2F::zero;
		SpriteFlip flip_ = SpriteFlip::none;
		RectangleF bounds_ = RectangleF::zero;
		Vector2F pixel_padding_ = Vector2F::zero;
	};
}
