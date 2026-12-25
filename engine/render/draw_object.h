#pragma once

#include "engine/render/colour.h"
#include "engine/render/render_resources.h"
#include "engine/math/rectangle_rotated.h"
#include "engine/math/vector2f.h"

namespace labrador
{
	// Base appearance state for the legacy SpriteSheet-backed drawable wrappers
	// (TextureObject, TextObject, Visual). New standalone drawables should
	// prefer Sprite (engine/render/sprite.h) and Label (engine/render/label.h).
	class DrawObject
	{
	public:
		virtual ~DrawObject() = default;
		// Holds no resource table and performs no resource lookup.
		DrawObject() = default;

		// Stores render_resources as a loan; this base never deletes it. The
		// table must outlive the resource-dependent operations of any drawable
		// using it. A null pointer still permits this base's appearance state
		// to be read and changed; it does not supply resources to a subclass.
		DrawObject(RenderResources* render_resources,
			const Colour& colour = Colour::white,
			float rotation = 0.0f,
			const Vector2F& origin = Vector2F::zero,
			SpriteFlip flip = SpriteFlip::none,
			float layer_depth = 0.0f);

	protected:
		virtual RenderResources* render_resources() const;
		virtual const Colour& colour() const;
		virtual float draw_rotation() const;
		virtual const Vector2F& origin() const;
		virtual SpriteFlip flip() const;

		// TextureObject and TextObject pass this to every draw
		// they make, and no backend reads it: what is on top is decided by the order of the draw calls into a list
		// (DrawList::draw_sprite in engine/render/renderer.h), never by depth.
		// A Scene draws its plain objects in the order they were added, then its
		// collision objects in the order they were added, then the overlay.
		virtual float layer_depth() const;

		virtual void set_colour(const Colour& colour);
		virtual void set_draw_rotation(float rotation);
		virtual void set_origin(const Vector2F& origin);
		virtual void set_flip(SpriteFlip flip);
		virtual void set_layer_depth(float layer_depth);

		void set_draw_rotation_by_rectangle_rotated(const RectangleRotated& rect);

	private:
		RenderResources* render_resources_ = nullptr;
		Colour colour_ = Colour::white;
		float draw_rotation_ = 0.0f;
		Vector2F origin_ = Vector2F::zero;
		SpriteFlip flip_ = SpriteFlip::none;
		float layer_depth_ = 0.0f;
	};
}
