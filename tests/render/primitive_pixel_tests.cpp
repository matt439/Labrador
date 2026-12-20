#include <doctest/doctest.h>

#include "engine/math/rectanglef.h"
#include "engine/math/rectanglei.h"
#include "engine/math/vector2f.h"
#include "engine/render/colour.h"
#include "engine/render/renderer.h"
#include "engine/render/resource_factory.h"
#include "tests/render/pixel_test_harness.h"

#include <string>
#include <tuple>
#include <vector>

using namespace labrador;
using namespace render_tests::pixel;

TEST_CASE("DrawList::set_clip_rect clips sprites to exact pixel bounds and clears cleanly")
{
	Harness harness;
	const RectangleF full(0.0f, 0.0f, static_cast<float>(buffer_side),
		static_cast<float>(buffer_side));

	DrawList list = harness.begin();
	list.set_clip_rect(RectangleI(10, 12, 20, 16));
	list.draw_sprite(harness.quad, Harness::white_texel(), full, Colour::red);
	list.clear_clip_rect();
	list.draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(40.0f, 40.0f, 8.0f, 8.0f), Colour(0.0f, 1.0f, 0.0f, 1.0f));
	// Analytic pixel-boundary assertion against known solid colours.
	harness.end_not_comparable();

	// Inside the clip rect [10, 30) x [12, 28) is red.
	CHECK(harness.at(10, 12) == red_pixel);
	CHECK(harness.at(29, 27) == red_pixel);
	// One pixel outside all four edges stays black.
	CHECK(harness.at(9, 12) == black_pixel);
	CHECK(harness.at(30, 12) == black_pixel);
	CHECK(harness.at(10, 11) == black_pixel);
	CHECK(harness.at(10, 28) == black_pixel);
	// After clear_clip_rect, drawing outside the old clip rect succeeds.
	CHECK(harness.at(44, 44) == green_pixel);

	// An empty clip rect draws nothing and does not clip the next frame's clear.
	DrawList second = harness.begin();
	CHECK_FALSE(second.clip_rect().has_value());
	second.set_clip_rect(RectangleI(10, 10, 0, 10));
	second.draw_sprite(harness.quad, Harness::white_texel(), full, Colour::red);
	// Analytic empty-clip assertion.
	harness.end_not_comparable();
	CHECK(harness.at(16, 16) == black_pixel);
	CHECK(harness.at(44, 44) == black_pixel);
}

TEST_CASE("DrawList::set_clip_rect intersects with a non-origin viewport")
{
	Harness harness;

	DrawList list = harness.begin();
	list.set_viewport(Viewport(16.0f, 16.0f, 32.0f, 32.0f));
	list.set_clip_rect(RectangleI(8, 24, 32, 32));
	list.draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(0.0f, 0.0f, 32.0f, 32.0f), Colour::blue);
	// Analytic viewport-intersection assertion against known solid colours.
	harness.end_not_comparable();

	// Intersection of viewport [16, 48) x [16, 48) and clip [8, 40) x [24, 56)
	// is [16, 40) x [24, 48).
	CHECK(harness.at(16, 24) == blue_pixel);
	CHECK(harness.at(39, 47) == blue_pixel);
	CHECK(harness.at(15, 24) == black_pixel);
	CHECK(harness.at(40, 24) == black_pixel);
	CHECK(harness.at(16, 23) == black_pixel);
	CHECK(harness.at(16, 48) == black_pixel);
}

TEST_CASE("DrawList::draw_triangles and draw_polygon rasterise filled geometry in call order")
{
	Harness harness;

	// CW red triangle on the left, CCW blue triangle on the right, and a green
	// convex diamond overlapping the middle.
	const PrimitiveVertex tris[6] = {
		{ Vector2F(4.0f, 4.0f), Colour::red },
		{ Vector2F(28.0f, 4.0f), Colour::red },
		{ Vector2F(4.0f, 28.0f), Colour::red },
		// CCW winding on the right: culling is disabled on all backends.
		{ Vector2F(60.0f, 4.0f), Colour::blue },
		{ Vector2F(36.0f, 4.0f), Colour::blue },
		{ Vector2F(60.0f, 28.0f), Colour::blue },
	};
	const Vector2F diamond[4] = {
		Vector2F(32.0f, 32.0f),
		Vector2F(48.0f, 44.0f),
		Vector2F(32.0f, 56.0f),
		Vector2F(16.0f, 44.0f),
	};

	DrawList list = harness.begin();
	list.draw_triangles(tris);
	list.draw_polygon(diamond, Colour(0.0f, 1.0f, 0.0f, 1.0f));
	// Interleaved sprite covers the centre of the diamond in call order.
	list.draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(28.0f, 40.0f, 8.0f, 8.0f), Colour::white);
	// Analytic solid-colour geometry assertion.
	harness.end_not_comparable();

	CHECK(harness.at(8, 8) == red_pixel);
	CHECK(harness.at(24, 24) == black_pixel);
	CHECK(harness.at(56, 8) == blue_pixel);
	CHECK(harness.at(32, 36) == green_pixel);
	CHECK(harness.at(32, 44) == white_pixel);
	CHECK(harness.at(16, 32) == black_pixel);
}

TEST_CASE("DrawList::draw_triangles supports per-vertex colour, clip_rect, and multi-batch chunking")
{
	Harness harness;

	// Build 3000 triangles (> 2730 max per flush) to prove chunking across
	// vertex-buffer wraps never splits a triangle or drops vertices.
	std::vector<PrimitiveVertex> many;
	many.reserve(3000 * 3);
	for (int index = 0; index < 3000; ++index)
	{
		if (index == 0)
		{
			// Place triangle 0 in an uncovered region inside the clip rect to
			// verify early batches survive subsequent vertex-buffer flushes.
			many.push_back({ Vector2F(16.0f, 20.0f), Colour::lime });
			many.push_back({ Vector2F(28.0f, 32.0f), Colour::lime });
			many.push_back({ Vector2F(16.0f, 32.0f), Colour::lime });
			continue;
		}
		const Colour colour = (index == 2999) ? Colour::red : Colour::blue;
		many.push_back({ Vector2F(0.0f, 0.0f), colour });
		many.push_back({ Vector2F(64.0f, 0.0f), colour });
		many.push_back({ Vector2F(64.0f, 64.0f), colour });
	}

	// Add a per-vertex colour triangle in the lower-left uncovered corner to
	// confirm smooth colour interpolation across vertices.
	const PrimitiveVertex interpolated[3] = {
		{ Vector2F(0.0f, 32.0f), Colour::red },
		{ Vector2F(16.0f, 64.0f), Colour::green },
		{ Vector2F(0.0f, 64.0f), Colour::blue },
	};

	DrawList list = harness.begin();
	list.set_clip_rect(RectangleI(16, 8, 32, 24));
	list.draw_triangles(many);
	list.clear_clip_rect();
	list.draw_triangles(interpolated);
	// Analytic chunked-batch + clip + interpolation assertion.
	harness.end_not_comparable();

	// Last triangle (red) wins inside clip [16, 48) x [8, 32) above diagonal.
	CHECK(harness.at(32, 12) == red_pixel);
	// First triangle (green) from the earliest batch survives below diagonal.
	CHECK(harness.at(19, 29) == green_pixel);
	// Interior of the interpolated triangle mixes red, green, and blue channels.
	const Pixel blended = harness.at(4, 52);
	CHECK(blended.r > 0);
	CHECK(blended.g > 0);
	CHECK(blended.b > 0);
	// Outside clip rect stays black.
	CHECK(harness.at(12, 8) == black_pixel);
	CHECK(harness.at(32, 34) == black_pixel);
}
