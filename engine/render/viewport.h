#pragma once

#include "engine/math/rectanglef.h"
#include "engine/math/rectanglei.h"
#include "engine/math/vector2f.h"

namespace labrador
{
	// A rectangle of the back buffer, plus a depth range, in the shape every
	// graphics API wants it. A render type and not a math one, because
	// the math library depends on nothing and knows nothing about drawing.
	//
	// min_depth and max_depth match the depth range fields every graphics API
	// expects on a viewport (e.g. D3D11_VIEWPORT and VkViewport).
	struct Viewport
	{
	public:
		float x = 0.0f;
		float y = 0.0f;
		float width = 0.0f;
		float height = 0.0f;
		float min_depth = 0.0f;
		float max_depth = 1.0f;

		Viewport() {}
		Viewport(const Viewport&) = default;
		Viewport& operator=(const Viewport&) = default;
		Viewport(float x, float y, float width, float height,
			float min_depth = 0.0f, float max_depth = 1.0f);
		explicit Viewport(const RectangleF& rectangle,
			float min_depth = 0.0f, float max_depth = 1.0f);
		explicit Viewport(const RectangleI& rectangle,
			float min_depth = 0.0f, float max_depth = 1.0f);

		RectangleF rectangle() const;
		Vector2F position() const;
		Vector2F size() const;

		// The whole pixels this viewport covers, and THE ONLY CONVERSION TO
		// THEM ANY BACKEND IS ALLOWED TO PERFORM.
		//
		// EACH EDGE, THEN THE DIFFERENCE, which is the rule
		// sprite_geometry.h's build_sprite_quad already states for a
		// destination rectangle and this is the same question about a bigger
		// one. Truncating the position and the size separately is the obvious
		// alternative and it loses rows: two panes splitting a height of 721
		// come out 360 and 360 that way, leaving the last row of the back
		// buffer covered by neither, where each-edge-then-the-difference gives
		// 360 and 361 and covers all of it.
		//
		// IT EXISTS BECAUSE A BACKEND CANNOT BE TRUSTED TO AGREE WITH ITSELF.
		// GL 3.3 core has no float glViewport - glViewportIndexedf is 4.1 - so
		// the GL backend has to make this conversion whatever the seam says.
		// Making it inline and then dividing by the UN-truncated float when
		// building the pixels-to-clip transform has the rasteriser and the
		// projection disagree about how big the viewport is, scaling every
		// sprite in a fractional pane by the ratio between them.
		// One rectangle, computed once, feeds both.
		RectangleI pixel_rect() const;

		Viewport& operator=(const RectangleF& rectangle);
		Viewport& operator=(const RectangleI& rectangle);

		bool operator==(const Viewport& other) const;
		bool operator!=(const Viewport& other) const;
	};
}
