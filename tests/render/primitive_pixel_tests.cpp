#include <doctest/doctest.h>

#include "engine/math/rectanglef.h"
#include "engine/math/rectanglei.h"
#include "engine/math/vector2f.h"
#include "engine/render/colour.h"
#include "engine/render/renderer.h"
#include "tests/render/pixel_test_harness.h"

#include <cmath>
#include <cstdlib>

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

	// Full-buffer check: [10, 30) x [12, 28) is red, [40, 48) x [40, 48) is green, else black.
	int mismatches = 0;
	for (int y = 0; y < buffer_side; ++y)
	{
		for (int x = 0; x < buffer_side; ++x)
		{
			const bool in_red = x >= 10 && x < 30 && y >= 12 && y < 28;
			const bool in_green = x >= 40 && x < 48 && y >= 40 && y < 48;
			const Pixel expected = in_red ? red_pixel : (in_green ? green_pixel : black_pixel);
			if (!(harness.at(x, y) == expected))
			{
				++mismatches;
			}
		}
	}
	CHECK(mismatches == 0);

	// An empty clip rect draws nothing and does not clip the next frame's clear.
	DrawList second = harness.begin();
	CHECK_FALSE(second.clip_rect().has_value());
	second.set_clip_rect(RectangleI(10, 10, 0, 10));
	second.draw_sprite(harness.quad, Harness::white_texel(), full, Colour::red);
	// Analytic empty-clip assertion.
	harness.end_not_comparable();
	CHECK(harness.ink_bounds() == RectangleI(0, 0, 0, 0));
}

TEST_CASE("DrawList::set_clip_rect handles negative origins/extents, text/polygon clipping, view isolation, and frame reset")
{
	Harness harness;
	const RectangleF full(0.0f, 0.0f, static_cast<float>(buffer_side),
		static_cast<float>(buffer_side));

	// Negative origin clips to [0, 12) x [0, 10).
	DrawList neg_origin = harness.begin();
	neg_origin.set_clip_rect(RectangleI(-4, -2, 16, 12));
	neg_origin.draw_sprite(harness.quad, Harness::white_texel(), full, Colour::red);
	harness.end_not_comparable();
	int mismatches = 0;
	for (int y = 0; y < buffer_side; ++y)
	{
		for (int x = 0; x < buffer_side; ++x)
		{
			const Pixel expected = (x < 12 && y < 10) ? red_pixel : black_pixel;
			if (!(harness.at(x, y) == expected))
			{
				++mismatches;
			}
		}
	}
	CHECK(mismatches == 0);

	// Next frame WITHOUT calling clear_clip_rect() resets clip automatically; negative width draws nothing.
	DrawList reset_check = harness.begin();
	CHECK_FALSE(reset_check.clip_rect().has_value());
	reset_check.set_clip_rect(RectangleI(10, 10, -8, 12));
	reset_check.draw_sprite(harness.quad, Harness::white_texel(), full, Colour::red);
	harness.end_not_comparable();
	CHECK(harness.ink_bounds() == RectangleI(0, 0, 0, 0));

	// Multi-view isolation + polygon & text clipping.
	const Vector2F quad_poly[4] = {
		Vector2F(0.0f, 0.0f), Vector2F(64.0f, 0.0f),
		Vector2F(64.0f, 64.0f), Vector2F(0.0f, 64.0f),
	};
	DrawList v0 = harness.begin(2);
	v0.set_clip_rect(RectangleI(0, 0, 16, 16));
	v0.draw_polygon(quad_poly, Colour::red);
	DrawList v1 = harness.view(1);
	CHECK_FALSE(v1.clip_rect().has_value());
	v1.set_clip_rect(RectangleI(32, 32, 24, 20));
	v1.draw_text(harness.font, L"MMMM", Vector2F(30.0f, 32.0f), Colour::lime);
	harness.end_not_comparable();
	CHECK(harness.at(8, 8) == red_pixel);
	CHECK(harness.at(20, 8) == black_pixel);
	for (int y = 0; y < buffer_side; ++y)
	{
		for (int x = 0; x < buffer_side; ++x)
		{
			const bool in_v0 = x < 16 && y < 16;
			const bool in_v1 = x >= 32 && x < 56 && y >= 32 && y < 52;
			if (!in_v0 && !in_v1)
			{
				CHECK(harness.at(x, y) == black_pixel);
			}
		}
	}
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
	int mismatches = 0;
	for (int y = 0; y < buffer_side; ++y)
	{
		for (int x = 0; x < buffer_side; ++x)
		{
			const bool in_blue = x >= 16 && x < 40 && y >= 24 && y < 48;
			const Pixel expected = in_blue ? blue_pixel : black_pixel;
			if (!(harness.at(x, y) == expected))
			{
				++mismatches;
			}
		}
	}
	CHECK(mismatches == 0);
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
	// Analytic solid-colour geometry assertion across the full 64x64 buffer
	// (skipping a 1-pixel band along diagonal edges where tie-breaking varies).
	harness.end_not_comparable();

	int mismatches = 0;
	for (int y = 0; y < buffer_side; ++y)
	{
		for (int x = 0; x < buffer_side; ++x)
		{
			const float px = static_cast<float>(x) + 0.5f;
			const float py = static_cast<float>(y) + 0.5f;
			if (x >= 28 && x < 36 && y >= 40 && y < 48)
			{
				if (!(harness.at(x, y) == white_pixel)) { ++mismatches; }
				continue;
			}
			const float red_diag = (px - 4.0f) + (py - 4.0f);
			if (px >= 4.0f && py >= 4.0f && std::abs(red_diag - 24.0f) <= 1.0f)
			{
				continue;
			}
			const float blue_diag = (60.0f - px) + (py - 4.0f);
			if (px <= 60.0f && py >= 4.0f && std::abs(blue_diag - 24.0f) <= 1.0f)
			{
				continue;
			}
			const float diamond_d = std::abs(px - 32.0f) / 16.0f + std::abs(py - 44.0f) / 12.0f;
			if (diamond_d >= 0.90f && diamond_d <= 1.10f)
			{
				continue;
			}
			Pixel expected = black_pixel;
			if (px >= 4.0f && py >= 4.0f && red_diag < 24.0f)
			{
				expected = red_pixel;
			}
			else if (px <= 60.0f && py >= 4.0f && blue_diag < 24.0f)
			{
				expected = blue_pixel;
			}
			else if (diamond_d < 0.90f)
			{
				expected = green_pixel;
			}
			if (!(harness.at(x, y) == expected))
			{
				++mismatches;
			}
		}
	}
	CHECK(mismatches == 0);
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
	// Analytic chunked-batch + clip + interpolation assertion across all 64x64 pixels.
	harness.end_not_comparable();

	int mismatches = 0;
	for (int y = 0; y < buffer_side; ++y)
	{
		for (int x = 0; x < buffer_side; ++x)
		{
			const float px = static_cast<float>(x) + 0.5f;
			const float py = static_cast<float>(y) + 0.5f;
			const Pixel p = harness.at(x, y);

			// Lower-left interpolated triangle: (0,32) red, (16,64) green, (0,64) blue.
			const float w_r = (64.0f - py) / 32.0f;
			const float w_g = px / 16.0f;
			const float w_b = 1.0f - w_r - w_g;
			if (w_r >= -0.08f && w_g >= -0.08f && w_b >= -0.08f)
			{
				if (w_r > 0.08f && w_g > 0.08f && w_b > 0.08f)
				{
					const int er = static_cast<int>(std::lround(w_r * 255.0f));
					const int eg = static_cast<int>(std::lround(w_g * 128.0f));
					const int eb = static_cast<int>(std::lround(w_b * 255.0f));
					if (std::abs(static_cast<int>(p.r) - er) > 12 ||
						std::abs(static_cast<int>(p.g) - eg) > 12 ||
						std::abs(static_cast<int>(p.b) - eb) > 12 ||
						p.a != 255)
					{
						++mismatches;
					}
				}
				continue;
			}

			// Clip rect [16, 48) x [8, 32).
			if (x >= 16 && x < 48 && y >= 8 && y < 32)
			{
				// Green triangle: (16,20), (28,32), (16,32) -> below red diagonal by 4px.
				const float green_diag = (px - 16.0f) - (py - 20.0f);
				const float red_diag = px - py;
				if (std::abs(red_diag) <= 1.0f || (y >= 20 && std::abs(green_diag) <= 1.0f))
				{
					continue;
				}
				if (red_diag > 1.0f)
				{
					if (!(p == red_pixel)) { ++mismatches; }
				}
				else if (y >= 20 && green_diag < -1.0f)
				{
					if (!(p == green_pixel)) { ++mismatches; }
				}
				else if (!(p == black_pixel))
				{
					++mismatches;
				}
				continue;
			}

			if (!(p == black_pixel))
			{
				++mismatches;
			}
		}
	}
	CHECK(mismatches == 0);
	const Pixel blended = harness.at(4, 52);
	CHECK(blended.r > 0);
	CHECK(blended.g > 0);
	CHECK(blended.b > 0);
}
