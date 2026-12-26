#include <doctest/doctest.h>

#include "engine/math/rectanglef.h"
#include "engine/math/rectanglei.h"
#include "engine/math/vector2f.h"
#include "engine/render/colour.h"
#include "engine/render/font.h"
#include "engine/render/render_resources.h"
#include "engine/render/renderer.h"
#include "engine/render/resource_factory.h"
#include "tests/render/pixel_test_harness.h"

#include <cstdlib>
#include <memory>
#include <stdexcept>

using namespace labrador;
using namespace render_tests::pixel;

TEST_CASE("Game render target draws top-row-first sprites and triangles and blits into a later view")
{
	Harness harness;
	const TextureHandle target = add_render_target(
		harness.renderer(), harness.resources(), "offscreen_orient", 32, 32);

	const PrimitiveVertex green_tri[3] = {
		{ Vector2F(16.0f, 4.0f), Colour(0.0f, 1.0f, 0.0f, 1.0f) },
		{ Vector2F(28.0f, 16.0f), Colour(0.0f, 1.0f, 0.0f, 1.0f) },
		{ Vector2F(16.0f, 16.0f), Colour(0.0f, 1.0f, 0.0f, 1.0f) },
	};

	harness.begin(2);
	harness.renderer().set_view_target(0, target);
	DrawList offscreen = harness.renderer().view(0);
	offscreen.draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(0.0f, 0.0f, 8.0f, 8.0f), Colour::red);
	offscreen.draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(24.0f, 24.0f, 8.0f, 8.0f), Colour::blue);
	offscreen.draw_triangles(green_tri);

	DrawList main = harness.renderer().view(1);
	main.draw_sprite(target, RectangleI(0, 0, 32, 32),
		RectangleF(16.0f, 16.0f, 32.0f, 32.0f), Colour::white);
	// Analytic orientation assertion for game-owned render targets.
	harness.end_not_comparable();

	// Full-buffer check against exact analytic rects/triangle.
	int mismatches = 0;
	for (int y = 0; y < buffer_side; ++y)
	{
		for (int x = 0; x < buffer_side; ++x)
		{
			const int tx = x - 16;
			const int ty = y - 16;
			Pixel expected = black_pixel;
			if (tx >= 0 && tx < 8 && ty >= 0 && ty < 8)
			{
				expected = red_pixel;
			}
			else if (tx >= 24 && tx < 32 && ty >= 24 && ty < 32)
			{
				expected = blue_pixel;
			}
			else if (tx >= 16 && tx < 28 && ty >= 4 && ty < 16 && (tx - 16) < (ty - 4))
			{
				expected = green_pixel;
			}
			else if (tx >= 16 && tx < 28 && ty >= 4 && ty < 16 && (tx - 16) == (ty - 4))
			{
				continue; // Diagonal edge tie-breaking varies slightly by backend.
			}
			if (!(harness.at(x, y) == expected))
			{
				++mismatches;
			}
		}
	}
	CHECK(mismatches == 0);
}

TEST_CASE("Game render target clears transparent each frame and blends cleanly over the back buffer")
{
	Harness harness;
	const TextureHandle target = add_render_target(
		harness.renderer(), harness.resources(), "offscreen_clear", 32, 32);

	// Frame 1: draw a red square into the left half of the target.
	harness.begin(2);
	harness.renderer().set_view_target(0, target);
	harness.renderer().view(0).draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(0.0f, 0.0f, 16.0f, 32.0f), Colour::red);

	DrawList main1 = harness.renderer().view(1);
	main1.draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(0.0f, 0.0f, 64.0f, 64.0f), Colour::blue);
	main1.draw_sprite(target, RectangleI(0, 0, 32, 32),
		RectangleF(16.0f, 16.0f, 32.0f, 32.0f), Colour::white);
	harness.end_not_comparable();

	// Left half of blit is red; right half of target was transparent -> blue shows through.
	int m1 = 0;
	for (int y = 0; y < buffer_side; ++y)
	{
		for (int x = 0; x < buffer_side; ++x)
		{
			const bool in_left = x >= 16 && x < 32 && y >= 16 && y < 48;
			const Pixel expected = in_left ? red_pixel : blue_pixel;
			if (!(harness.at(x, y) == expected)) { ++m1; }
		}
	}
	CHECK(m1 == 0);

	// Frame 2: draw nothing to the left half and a green square to the right half.
	// Frame 1's red square must not leak across frames.
	harness.begin(2);
	harness.renderer().set_view_target(0, target);
	harness.renderer().view(0).draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(16.0f, 0.0f, 16.0f, 32.0f), Colour(0.0f, 1.0f, 0.0f, 1.0f));

	DrawList main2 = harness.renderer().view(1);
	main2.draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(0.0f, 0.0f, 64.0f, 64.0f), Colour::blue);
	main2.draw_sprite(target, RectangleI(0, 0, 32, 32),
		RectangleF(16.0f, 16.0f, 32.0f, 32.0f), Colour::white);
	harness.end_not_comparable();

	int m2 = 0;
	for (int y = 0; y < buffer_side; ++y)
	{
		for (int x = 0; x < buffer_side; ++x)
		{
			const bool in_right = x >= 32 && x < 48 && y >= 16 && y < 48;
			const Pixel expected = in_right ? green_pixel : blue_pixel;
			if (!(harness.at(x, y) == expected)) { ++m2; }
		}
	}
	CHECK(m2 == 0);
}

TEST_CASE("Game render targets can chain across views in a single frame")
{
	Harness harness;
	const TextureHandle target_a = add_render_target(
		harness.renderer(), harness.resources(), "chain_a", 16, 16);
	const TextureHandle target_b = add_render_target(
		harness.renderer(), harness.resources(), "chain_b", 32, 32);

	harness.begin(3);
	harness.renderer().set_view_target(0, target_a);
	harness.renderer().view(0).draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(0.0f, 0.0f, 16.0f, 16.0f), Colour::red);

	harness.renderer().set_view_target(1, target_b);
	harness.renderer().view(1).draw_sprite(target_a,
		RectangleI(0, 0, 16, 16),
		RectangleF(8.0f, 8.0f, 16.0f, 16.0f), Colour::white);

	harness.renderer().view(2).draw_sprite(target_b,
		RectangleI(0, 0, 32, 32),
		RectangleF(16.0f, 16.0f, 32.0f, 32.0f), Colour::white);
	harness.end_not_comparable();

	// target_a (16x16 red) at (8,8) inside target_b -> at (24..40, 24..40) on screen.
	int mismatches = 0;
	for (int y = 0; y < buffer_side; ++y)
	{
		for (int x = 0; x < buffer_side; ++x)
		{
			const bool in_red = x >= 24 && x < 40 && y >= 24 && y < 40;
			const Pixel expected = in_red ? red_pixel : black_pixel;
			if (!(harness.at(x, y) == expected)) { ++mismatches; }
		}
	}
	CHECK(mismatches == 0);
}

TEST_CASE("DrawList::set_clip_rect clips top-row-first coordinates inside a game render target")
{
	Harness harness;
	const TextureHandle target = add_render_target(
		harness.renderer(), harness.resources(), "offscreen_clip", 32, 32);

	harness.begin(2);
	harness.renderer().set_view_target(0, target);
	DrawList offscreen = harness.renderer().view(0);
	offscreen.set_clip_rect(RectangleI(4, 2, 12, 10));
	offscreen.draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(0.0f, 0.0f, 32.0f, 32.0f), Colour::red);

	harness.renderer().view(1).draw_sprite(target,
		RectangleI(0, 0, 32, 32),
		RectangleF(16.0f, 16.0f, 32.0f, 32.0f), Colour::white);
	harness.end_not_comparable();

	// Clip [4, 16) x [2, 12) in target -> [20, 32) x [18, 28) on screen.
	int mismatches = 0;
	for (int y = 0; y < buffer_side; ++y)
	{
		for (int x = 0; x < buffer_side; ++x)
		{
			const bool in_red = x >= 20 && x < 32 && y >= 18 && y < 28;
			const Pixel expected = in_red ? red_pixel : black_pixel;
			if (!(harness.at(x, y) == expected)) { ++mismatches; }
		}
	}
	CHECK(mismatches == 0);
}

TEST_CASE("Game render targets clear once when targeted out of order across views")
{
	Harness harness;
	const TextureHandle target = add_render_target(
		harness.renderer(), harness.resources(), "ooo_clear", 32, 32);

	harness.begin(3);
	harness.renderer().set_view_target(1, target);
	harness.renderer().set_view_target(0, target);
	harness.renderer().view(0).draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(0.0f, 0.0f, 16.0f, 32.0f), Colour::red);
	harness.renderer().view(1).draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(16.0f, 0.0f, 16.0f, 32.0f), Colour::blue);
	harness.renderer().view(2).draw_sprite(target, RectangleI(0, 0, 32, 32),
		RectangleF(0.0f, 0.0f, 32.0f, 32.0f), Colour::white);
	harness.end_not_comparable();

	int mismatches = 0;
	for (int y = 0; y < buffer_side; ++y)
	{
		for (int x = 0; x < buffer_side; ++x)
		{
			Pixel expected = black_pixel;
			if (x < 16 && y < 32) { expected = red_pixel; }
			else if (x >= 16 && x < 32 && y < 32) { expected = blue_pixel; }
			if (!(harness.at(x, y) == expected)) { ++mismatches; }
		}
	}
	CHECK(mismatches == 0);
}

TEST_CASE("Failed set_view_target preserves the view clip_rect and drawability")
{
	Harness harness;
	harness.begin(1);
	DrawList view = harness.renderer().view(0);
	view.set_clip_rect(RectangleI(8, 8, 16, 16));
	CHECK_THROWS_AS(harness.renderer().set_view_target(0, harness.quad), std::invalid_argument);
	const std::optional<RectangleI> clip = view.clip_rect();
	REQUIRE(clip.has_value());
	CHECK(*clip == RectangleI(8, 8, 16, 16));
	view.draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(0.0f, 0.0f, 64.0f, 64.0f), Colour::lime);
	harness.end_not_comparable();

	int mismatches = 0;
	for (int y = 0; y < buffer_side; ++y)
	{
		for (int x = 0; x < buffer_side; ++x)
		{
			const bool in_green = x >= 8 && x < 24 && y >= 8 && y < 24;
			const Pixel expected = in_green ? green_pixel : black_pixel;
			if (!(harness.at(x, y) == expected)) { ++mismatches; }
		}
	}
	CHECK(mismatches == 0);
}

TEST_CASE("Sampling a freshly created render target before any draw reads transparent black")
{
	Harness harness;
	const TextureHandle target = add_render_target(
		harness.renderer(), harness.resources(), "fresh_rt", 32, 32);

	DrawList main = harness.begin();
	main.draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(0.0f, 0.0f, 64.0f, 64.0f), Colour::blue);
	main.draw_sprite(target, RectangleI(0, 0, 32, 32),
		RectangleF(16.0f, 16.0f, 32.0f, 32.0f), Colour::white);
	harness.end_not_comparable();

	int mismatches = 0;
	for (int y = 0; y < buffer_side; ++y)
	{
		for (int x = 0; x < buffer_side; ++x)
		{
			if (!(harness.at(x, y) == blue_pixel)) { ++mismatches; }
		}
	}
	CHECK(mismatches == 0);
}

TEST_CASE("Game render target composes with post effects and begin_overlay")
{
	Harness harness;
	const TextureHandle target = add_render_target(
		harness.renderer(), harness.resources(), "rt_post_overlay", 32, 32);
	const PostEffect crt_chain[] = { PostEffect::crt };
	CrtSettings half;
	half.screen = RectangleF(0.0f, 0.0f, static_cast<float>(buffer_side),
		static_cast<float>(buffer_side));
	half.brightness = 0.5f;
	harness.renderer().set_post_effects(crt_chain);
	harness.renderer().set_post_values(PostEffect::crt,
		crt_values(half, Vector2F(static_cast<float>(buffer_side),
			static_cast<float>(buffer_side))));

	harness.begin(2);
	harness.renderer().set_view_target(0, target);
	harness.renderer().view(0).draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(0.0f, 0.0f, 32.0f, 32.0f), Colour::red);
	harness.renderer().view(1).draw_sprite(target, RectangleI(0, 0, 32, 32),
		RectangleF(16.0f, 16.0f, 32.0f, 32.0f), Colour::white);
	harness.renderer().begin_overlay();
	harness.renderer().view(2).draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(0.0f, 0.0f, 16.0f, 16.0f), Colour::lime);
	harness.end_not_comparable();

	// View 1 (carrying view 0's RT) passes through brightness=0.5 ONCE (~128 red, not ~64);
	// view 2 overlay bypasses post entirely (full 255 green).
	int mismatches = 0;
	for (int y = 0; y < buffer_side; ++y)
	{
		for (int x = 0; x < buffer_side; ++x)
		{
			const Pixel p = harness.at(x, y);
			if (x < 16 && y < 16)
			{
				if (!(p == green_pixel)) { ++mismatches; }
			}
			else if (x >= 16 && x < 48 && y >= 16 && y < 48)
			{
				if (std::abs(static_cast<int>(p.r) - 128) > 2 || p.g != 0 || p.b != 0 || p.a != 255)
				{
					++mismatches;
				}
			}
			else if (!(p == black_pixel))
			{
				++mismatches;
			}
		}
	}
	CHECK(mismatches == 0);
}

TEST_CASE("set_view_target unbinds, resets viewport/clip_rect, and rejects touched views, post-submit, and sprite self-sampling")
{
	Harness harness;
	const TextureHandle target = add_render_target(
		harness.renderer(), harness.resources(), "unbind_rt", 32, 32);

	harness.begin(1);
	DrawList view = harness.renderer().view(0);
	view.set_clip_rect(RectangleI(2, 2, 4, 4));
	harness.renderer().set_view_target(0, target);
	CHECK(view.viewport() == Viewport(0.0f, 0.0f, 32.0f, 32.0f));
	CHECK_FALSE(view.clip_rect().has_value());
	// Unbind back to back buffer.
	harness.renderer().set_view_target(0, TextureHandle{});
	CHECK(view.viewport() == Viewport(0.0f, 0.0f, 64.0f, 64.0f));
	// Bind again, touch view with sprite, then verify touched-view and self-sampling refusals.
	harness.renderer().set_view_target(0, target);
	CHECK_THROWS_AS(view.draw_sprite(target, RectangleI(0, 0, 32, 32),
		RectangleF(0.0f, 0.0f, 32.0f, 32.0f), Colour::white), std::logic_error);
	view.draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(0.0f, 0.0f, 16.0f, 16.0f), Colour::red);
	CHECK_THROWS_AS(harness.renderer().set_view_target(0, TextureHandle{}), std::logic_error);
	harness.renderer().submit();
	CHECK_THROWS_AS(harness.renderer().set_view_target(0, TextureHandle{}), std::logic_error);
	harness.renderer().end_frame();
}

TEST_CASE("Zero-sized window resize with post effects active recovers cleanly")
{
	Harness harness;
	const PostEffect identity_chain[] = { PostEffect::identity };
	harness.renderer().set_post_effects(identity_chain);
	CHECK_NOTHROW(harness.renderer().window_size_changed(0, 0));
	CHECK_NOTHROW(harness.renderer().window_size_changed(
		static_cast<int>(harness.buffer_size().x),
		static_cast<int>(harness.buffer_size().y)));

	DrawList list = harness.begin();
	list.draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(0.0f, 0.0f, 64.0f, 64.0f), Colour::blue);
	harness.end_not_comparable();

	int mismatches = 0;
	for (int y = 0; y < buffer_side; ++y)
	{
		for (int x = 0; x < buffer_side; ++x)
		{
			if (!(harness.at(x, y) == blue_pixel)) { ++mismatches; }
		}
	}
	CHECK(mismatches == 0);
}

TEST_CASE("DrawList::draw_text refuses to sample the view's own render target")
{
	Harness harness;
	const TextureHandle target = add_render_target(
		harness.renderer(), harness.resources(), "rt_font_atlas", 16, 16);
	harness.resources().add_font("rt_font", std::make_unique<Font>(target,
		std::vector<Glyph>{ Glyph{ U'A', RectangleI(0, 0, 4, 4), 0.0f, 0.0f, 4.0f } },
		8.0f));
	const FontHandle rt_font = harness.resources().resolve_sprite_font("rt_font");

	harness.begin(1);
	harness.renderer().set_view_target(0, target);
	CHECK_THROWS_AS(
		harness.renderer().view(0).draw_text(rt_font, "A", Vector2F::zero,
			Colour::white),
		std::logic_error);
	harness.end_not_comparable();
}

TEST_CASE("Render target survives release_device_resources and restore_render_targets")
{
	Harness harness;
	const TextureHandle target = add_render_target(
		harness.renderer(), harness.resources(), "restored_rt", 32, 32);
	harness.resources().release_device_resources();
	add_white_texture(harness.renderer(), harness.resources());
	load_texture_asset(harness.renderer(), harness.resources(), "./content/", "quad");
	restore_render_targets(harness.renderer(), harness.resources());
	CHECK(harness.resources().is_render_target(target));
	CHECK(harness.resources().texture_size(target) == Vector2I(32, 32));

	harness.begin(2);
	harness.renderer().set_view_target(0, target);
	harness.renderer().view(0).draw_sprite(harness.quad, Harness::white_texel(),
		RectangleF(0.0f, 0.0f, 32.0f, 32.0f), Colour(0.0f, 1.0f, 0.0f, 1.0f));
	harness.renderer().view(1).draw_sprite(target, RectangleI(0, 0, 32, 32),
		RectangleF(0.0f, 0.0f, 32.0f, 32.0f), Colour::white);
	harness.end_not_comparable();
	int mismatches = 0;
	for (int y = 0; y < buffer_side; ++y)
	{
		for (int x = 0; x < buffer_side; ++x)
		{
			const bool in_green = x < 32 && y < 32;
			const Pixel expected = in_green ? green_pixel : black_pixel;
			if (!(harness.at(x, y) == expected)) { ++mismatches; }
		}
	}
	CHECK(mismatches == 0);
}
