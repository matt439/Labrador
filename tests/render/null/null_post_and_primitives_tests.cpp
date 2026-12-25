#include <doctest/doctest.h>

#include "engine/math/rectanglef.h"
#include "engine/math/vector2f.h"
#include "engine/render/camera.h"
#include "engine/render/colour.h"
#include "engine/render/font.h"
#include "engine/render/null/recording.h"
#include "engine/render/post_effect.h"
#include "engine/render/render_resources.h"
#include "engine/render/renderer.h"
#include "engine/render/resource_factory.h"
#include "engine/render/sprite.h"
#include "engine/render/viewport.h"
#include "tests/render/null/null_test_harness.h"

#include <memory>
#include <stdexcept>
#include <tuple>
#include <vector>

using namespace labrador;
using namespace render_tests::null_backend;

// --- the post stage (docs/effects.md#13) ------------------------------

TEST_CASE("POST: no chain records no pass")
{
	Harness harness;
	harness.begin(2);
	std::ignore = harness.end();
	CHECK(recorded_passes(harness.renderer()).empty());
}

TEST_CASE("POST: one pass a frame, whatever the view count, after the processed views")
{
	Harness harness;
	const PostEffect chain[] = { PostEffect::identity };
	harness.renderer().set_post_effects(chain);

	DrawList list = harness.begin(3);
	list.draw_sprite(harness.quad, Harness::whole(),
		RectangleF(0.0f, 0.0f, 2.0f, 2.0f), Colour::white, 0.0f,
		Vector2F::zero, SpriteFlip::none, 0.0f);
	harness.renderer().begin_overlay();
	CHECK(harness.renderer().view_count() == 4);
	std::ignore = harness.end();

	const std::vector<RecordedPass>& passes =
		recorded_passes(harness.renderer());
	REQUIRE(passes.size() == 1);
	CHECK(passes[0].effect == PostEffect::identity);
	CHECK(passes[0].processed_views == 3);
	CHECK(passes[0].width == 640);
	CHECK(passes[0].height == 480);

	// A second submit adds nothing, and the next frame starts empty.
	harness.renderer().submit();
	CHECK(recorded_passes(harness.renderer()).size() == 1);
	harness.renderer().end_frame();
	harness.renderer().begin_frame();
	CHECK(recorded_passes(harness.renderer()).empty());
}

TEST_CASE("POST: with no overlay, every declared view is processed")
{
	Harness harness;
	const PostEffect chain[] = { PostEffect::identity };
	harness.renderer().set_post_effects(chain);
	harness.begin(2);
	std::ignore = harness.end();
	REQUIRE(recorded_passes(harness.renderer()).size() == 1);
	CHECK(recorded_passes(harness.renderer())[0].processed_views == 2);
}

TEST_CASE("POST: the chain and the overlay refuse what they refuse")
{
	Harness harness;
	Renderer& renderer = harness.renderer();
	const PostEffect chain[] = { PostEffect::identity };

	CHECK_THROWS_AS(renderer.begin_overlay(), std::logic_error);

	harness.begin();
	CHECK_THROWS_AS(renderer.set_post_effects(chain), std::logic_error);
	renderer.begin_overlay();
	CHECK_THROWS_AS(renderer.begin_overlay(), std::logic_error);
	renderer.submit();
	renderer.end_frame();

	harness.begin(4);
	CHECK_THROWS_AS(renderer.begin_overlay(), std::out_of_range);
	renderer.submit();
	renderer.end_frame();

	// Legal again between frames.
	renderer.set_post_effects(chain);
}

TEST_CASE("POST: a pass records the values set_post_values gave, and refuses an effect not in the chain")
{
	Harness harness;
	Renderer& renderer = harness.renderer();
	PostValues values;
	values.values[4] = 0.25f;

	CHECK_THROWS_AS(renderer.set_post_values(PostEffect::identity, values),
		std::invalid_argument);

	const PostEffect chain[] = { PostEffect::identity };
	renderer.set_post_effects(chain);
	harness.begin();
	renderer.set_post_values(PostEffect::identity, values);
	std::ignore = harness.end();

	REQUIRE(recorded_passes(renderer).size() == 1);
	CHECK(recorded_passes(renderer)[0].values.values[4] == 0.25f);
}

TEST_CASE("POST: a count lowered below the overlay leaves fewer processed views")
{
	Harness harness;
	Renderer& renderer = harness.renderer();
	const PostEffect chain[] = { PostEffect::identity };
	renderer.set_post_effects(chain);

	harness.begin(2);
	renderer.begin_overlay();
	renderer.set_view_count(1);
	std::ignore = harness.end();
	REQUIRE(recorded_passes(renderer).size() == 1);
	CHECK(recorded_passes(renderer)[0].processed_views == 1);
}

TEST_CASE("POST: a neutral CRT is recorded as the identity a device draws")
{
	Harness harness;
	Renderer& renderer = harness.renderer();
	const PostEffect chain[] = { PostEffect::crt };
	renderer.set_post_effects(chain);

	// Never set: no screen, so neutral.
	harness.begin();
	std::ignore = harness.end();
	REQUIRE(recorded_passes(renderer).size() == 1);
	CHECK(recorded_passes(renderer)[0].effect == PostEffect::identity);
	renderer.end_frame();

	CrtSettings settings;
	settings.screen = RectangleF(0.0f, 0.0f, 640.0f, 480.0f);
	renderer.set_post_values(PostEffect::crt,
		crt_values(settings, Vector2F(640.0f, 480.0f)));
	harness.begin();
	std::ignore = harness.end();
	CHECK(recorded_passes(renderer)[0].effect == PostEffect::identity);
	renderer.end_frame();

	settings.vignette = 0.5f;
	renderer.set_post_values(PostEffect::crt,
		crt_values(settings, Vector2F(640.0f, 480.0f)));
	harness.begin();
	std::ignore = harness.end();
	CHECK(recorded_passes(renderer)[0].effect == PostEffect::crt);
}

TEST_CASE("draw_rect, defaulted draw_sprite and Sprite record expected quads")
{
	Harness harness;
	Renderer& renderer = harness.renderer();
	RenderResources& resources = harness.resources();

	// draw_rect throws loudly if add_white_texture was never called.
	harness.begin();
	CHECK_THROWS_AS(
		renderer.view(0).draw_rect(RectangleF(0.0f, 0.0f, 10.0f, 10.0f),
			Colour::red),
		std::out_of_range);
	std::ignore = harness.end();
	renderer.end_frame();

	add_white_texture(renderer, resources);
	Sprite sprite("quad", Vector2F(10.0f, 20.0f), &resources, Colour::white,
		4.0f);
	CHECK(sprite.texture() == harness.quad);
	CHECK(sprite.size() == Vector2F(8.0f, 8.0f));

	DrawList list = harness.begin();
	list.draw_rect(RectangleF(4.0f, 8.0f, 20.0f, 12.0f), Colour::blue);
	list.draw_sprite(harness.quad, Harness::whole(),
		RectangleF(0.0f, 0.0f, 16.0f, 16.0f));
	sprite.draw(list);
	const std::vector<RecordedSprite> draws = harness.end();

	REQUIRE(draws.size() == 3);
	CHECK(draws[0].texture == resources.white_texture());
	CHECK(draws[0].corners[0].colour == Colour::blue);
	CHECK(draws[1].texture == harness.quad);
	CHECK(draws[1].corners[0].colour == Colour::white);
	CHECK(draws[2].texture == harness.quad);
	CHECK(draws[2].corners[3].position == Vector2F(18.0f, 28.0f));
}

TEST_CASE("DrawList::draw_text UTF-8 overload records identical quads to wide")
{
	Harness harness;
	RenderResources& resources = harness.resources();
	CHECK(resources.measure_text(harness.font, "Hello") ==
		resources.measure_text(harness.font, L"Hello"));
	CHECK(resources.can_render(harness.font, "Hello"));

	DrawList wide_list = harness.begin();
	wide_list.draw_text(harness.font, L"Hello", Vector2F(12.0f, 24.0f),
		Colour::gold);
	const std::vector<RecordedSprite> wide_draws = harness.end();
	harness.renderer().end_frame();

	DrawList utf8_list = harness.begin();
	utf8_list.draw_text(harness.font, "Hello", Vector2F(12.0f, 24.0f),
		Colour::gold);
	const std::vector<RecordedSprite> utf8_draws = harness.end();

	REQUIRE(utf8_draws.size() == wide_draws.size());
	REQUIRE(!utf8_draws.empty());
	for (size_t i = 0; i < utf8_draws.size(); ++i)
	{
		CHECK(utf8_draws[i].texture == wide_draws[i].texture);
		for (int c = 0; c < 4; ++c)
		{
			CHECK(utf8_draws[i].corners[c].position ==
				wide_draws[i].corners[c].position);
			CHECK(utf8_draws[i].corners[c].texcoord ==
				wide_draws[i].corners[c].texcoord);
			CHECK(utf8_draws[i].corners[c].colour ==
				wide_draws[i].corners[c].colour);
		}
	}
}

TEST_CASE("DrawList clip_rect records per-draw scissor state and resets each frame")
{
	Harness harness;
	DrawList list = harness.begin();
	CHECK_FALSE(list.clip_rect().has_value());

	list.draw_sprite(harness.quad, Harness::whole(),
		RectangleF(0.0f, 0.0f, 16.0f, 16.0f));

	const RectangleI clip(4, 6, 20, 12);
	list.set_clip_rect(clip);
	REQUIRE(list.clip_rect().has_value());
	CHECK(*list.clip_rect() == clip);
	list.draw_sprite(harness.quad, Harness::whole(),
		RectangleF(0.0f, 0.0f, 32.0f, 32.0f));

	list.clear_clip_rect();
	CHECK_FALSE(list.clip_rect().has_value());
	list.draw_sprite(harness.quad, Harness::whole(),
		RectangleF(0.0f, 0.0f, 16.0f, 16.0f));

	const std::vector<RecordedSprite> draws = harness.end();
	REQUIRE(draws.size() == 3);
	CHECK_FALSE(draws[0].clip_rect.has_value());
	REQUIRE(draws[1].clip_rect.has_value());
	CHECK(*draws[1].clip_rect == clip);
	CHECK_FALSE(draws[2].clip_rect.has_value());

	harness.renderer().end_frame();

	DrawList next = harness.begin();
	CHECK_FALSE(next.clip_rect().has_value());
}

TEST_CASE("DrawList::draw_triangles and draw_polygon validate, transform, and record triangles")
{
	Harness harness;

	// Without white_texture installed, non-empty draws throw out_of_range.
	const PrimitiveVertex one_tri[3] = {
		{ Vector2F(0.0f, 0.0f), Colour::red },
		{ Vector2F(10.0f, 0.0f), Colour::green },
		{ Vector2F(0.0f, 10.0f), Colour::blue },
	};
	DrawList missing = harness.begin();
	CHECK_THROWS_AS(missing.draw_triangles(one_tri), std::out_of_range);
	// Empty span and < 3 polygon points are no-ops.
	missing.draw_triangles({});
	const Vector2F two_pts[2] = { Vector2F(0.0f, 0.0f), Vector2F(5.0f, 5.0f) };
	missing.draw_polygon(two_pts, Colour::red);
	harness.end();
	harness.renderer().end_frame();

	add_white_texture(harness.renderer(), harness.resources());

	DrawList list = harness.begin();
	const PrimitiveVertex bad_count[2] = { one_tri[0], one_tri[1] };
	CHECK_THROWS_AS(list.draw_triangles(bad_count), std::invalid_argument);

	const Camera camera(Vector2F(10.0f, 20.0f), 1.0f);
	list.set_camera(camera);
	list.set_clip_rect(RectangleI(2, 4, 30, 40));
	list.draw_triangles(one_tri);

	const Vector2F quad_pts[4] = {
		Vector2F(10.0f, 20.0f),
		Vector2F(20.0f, 20.0f),
		Vector2F(20.0f, 30.0f),
		Vector2F(10.0f, 30.0f),
	};
	list.draw_polygon(quad_pts, Colour::gold);
	harness.end();

	const std::vector<RecordedTriangle>& tris =
		recorded_triangles(harness.renderer());
	REQUIRE(tris.size() == 3);
	CHECK(tris[0].view == 0);
	REQUIRE(tris[0].clip_rect.has_value());
	CHECK(*tris[0].clip_rect == RectangleI(2, 4, 30, 40));
	CHECK(tris[0].vertices[0].position == Vector2F(-10.0f, -20.0f));
	CHECK(tris[0].vertices[1].position == Vector2F(0.0f, -20.0f));
	CHECK(tris[0].vertices[2].position == Vector2F(-10.0f, -10.0f));
	CHECK(tris[0].vertices[0].colour == Colour::red);
	CHECK(tris[1].vertices[0].colour == Colour::gold);
	CHECK(tris[2].vertices[2].position == Vector2F(0.0f, 10.0f));
}

TEST_CASE("Game-owned offscreen render targets: creation, view binding, validation, and restore")
{
	Harness harness;
	Renderer& renderer = harness.renderer();
	RenderResources& resources = harness.resources();

	// Invalid dimensions and empty names are rejected.
	CHECK_THROWS_AS(
		add_render_target(renderer, resources, "bad_w", 0, 32),
		std::invalid_argument);
	CHECK_THROWS_AS(
		add_render_target(renderer, resources, "bad_h", 32, 0),
		std::invalid_argument);
	CHECK_THROWS_AS(
		add_render_target(renderer, resources, "", 32, 32),
		std::invalid_argument);

	// Ordinary textures are not render targets.
	CHECK_FALSE(resources.is_render_target(harness.quad));

	const TextureHandle target = add_render_target(renderer, resources,
		"minimap", 32, 24);
	CHECK(resources.is_render_target(target));
	CHECK(resources.texture_size(target) == Vector2I(32, 24));

	// set_view_target requires an open frame and a valid render target.
	CHECK_THROWS_AS(renderer.set_view_target(0, target), std::logic_error);
	CHECK_THROWS_AS(std::ignore = renderer.view_target(0), std::out_of_range);

	harness.begin(2);
	CHECK(renderer.view_target(0) == TextureHandle{});
	CHECK_THROWS_AS(renderer.set_view_target(0, harness.quad),
		std::invalid_argument);
	CHECK_THROWS_AS(renderer.set_view_target(2, target), std::out_of_range);

	renderer.set_view_target(0, target);
	CHECK(renderer.view_target(0) == target);

	// Sampling a view's own render target is rejected.
	CHECK_THROWS_AS(
		renderer.view(0).draw_sprite(target, Harness::whole(),
			RectangleF(0.0f, 0.0f, 16.0f, 16.0f)),
		std::logic_error);
	resources.add_font("rt_font", std::make_unique<Font>(target,
		std::vector<Glyph>{ Glyph{ U'A', RectangleI(0, 0, 4, 4), 0.0f, 0.0f, 4.0f } },
		8.0f));
	const FontHandle rt_font = resources.resolve_sprite_font("rt_font");
	CHECK_THROWS_AS(
		renderer.view(0).draw_text(rt_font, "A", Vector2F::zero, Colour::white),
		std::logic_error);

	// Drawing another texture into the target and sampling the target from a
	// later view succeeds.
	renderer.view(0).draw_sprite(harness.quad, Harness::whole(),
		RectangleF(0.0f, 0.0f, 16.0f, 16.0f));
	renderer.view(1).draw_sprite(target, Harness::whole(),
		RectangleF(0.0f, 0.0f, 32.0f, 24.0f));

	const std::vector<RecordedSprite> draws = harness.end();
	REQUIRE(draws.size() == 2);
	CHECK(draws[0].view == 0);
	CHECK(draws[0].target == target);
	CHECK(draws[0].order == 0);
	CHECK(draws[0].texture == harness.quad);
	CHECK(draws[1].view == 1);
	CHECK_FALSE(draws[1].target.valid());
	CHECK(draws[1].order == 1);
	CHECK(draws[1].texture == target);
	renderer.end_frame();

	// View targets reset on the next frame.
	harness.begin(1);
	CHECK(renderer.view_target(0) == TextureHandle{});
	std::ignore = harness.end();
	renderer.end_frame();

	// Simulate device loss clearing device textures before restoring targets.
	resources.release_device_resources();
	// restore_render_targets recreates the target under the same handle.
	restore_render_targets(renderer, resources);
	CHECK(resources.is_render_target(target));
	CHECK(resources.texture_size(target) == Vector2I(32, 24));
}

TEST_CASE("null begin_overlay restores default back-buffer viewport and tracks cross-primitive order")
{
	Harness harness;
	Renderer& renderer = harness.renderer();
	add_white_texture(renderer, harness.resources());

	harness.begin(1);
	const Viewport custom(4.0f, 5.0f, 16.0f, 12.0f);
	renderer.view(0).set_viewport(custom);
	renderer.view(0).draw_sprite(harness.quad, Harness::whole(),
		RectangleF(0.0f, 0.0f, 8.0f, 8.0f));
	const PrimitiveVertex tri[3] = {
		{ Vector2F(0.0f, 0.0f), Colour::white },
		{ Vector2F(8.0f, 0.0f), Colour::white },
		{ Vector2F(0.0f, 8.0f), Colour::white },
	};
	renderer.view(0).draw_triangles(tri);
	renderer.begin_overlay();
	CHECK(renderer.view(1).viewport().width == renderer.back_buffer_size().x);
	CHECK(renderer.view(1).viewport().height == renderer.back_buffer_size().y);
	renderer.view(1).draw_sprite(harness.quad, Harness::whole(),
		RectangleF(1.0f, 1.0f, 4.0f, 4.0f));
	const std::vector<RecordedSprite> sprites = harness.end();
	const std::vector<RecordedTriangle>& triangles = recorded_triangles(renderer);
	REQUIRE(sprites.size() == 2);
	REQUIRE(triangles.size() == 1);
	CHECK(sprites[0].order < triangles[0].order);
	CHECK(triangles[0].order < sprites[1].order);
	renderer.end_frame();
}

TEST_CASE("DrawList filter(), whole-texture draw_sprite overloads, clear colour, and frame_stats")
{
	Harness harness;
	Renderer& renderer = harness.renderer();
	add_white_texture(renderer, harness.resources());
	const TextureHandle target =
		add_render_target(renderer, harness.resources(), "stats_rt", 32, 32);

	CHECK(renderer.clear_colour() == Colour::black);
	const Colour cornflower(0.25f, 0.5f, 0.75f, 1.0f);
	renderer.set_clear_colour(cornflower);
	CHECK(renderer.clear_colour() == cornflower);
	CHECK(recorded_clear_colour(renderer) == cornflower);

	const PostEffect chain[] = { PostEffect::identity };
	renderer.set_post_effects(chain);

	DrawList view0 = harness.begin(2);
	CHECK(view0.filter() == TextureFilter::point);
	view0.set_filter(TextureFilter::linear);
	CHECK(view0.filter() == TextureFilter::linear);
	view0.set_filter(TextureFilter::linear);
	view0.set_clip_rect(RectangleI(2, 3, 20, 20));
	view0.draw_sprite(harness.quad, RectangleF(4.0f, 5.0f, 16.0f, 12.0f),
		Colour::white);
	view0.draw_sprite(harness.quad, Vector2F(10.0f, 20.0f), Colour::red);
	const PrimitiveVertex tri[3] = {
		{ Vector2F(0.0f, 0.0f), Colour::white },
		{ Vector2F(4.0f, 0.0f), Colour::white },
		{ Vector2F(0.0f, 4.0f), Colour::white },
	};
	view0.draw_triangles(tri);
	view0.clear_clip_rect();

	renderer.set_view_target(1, target);
	DrawList view1 = renderer.view(1);
	view1.draw_sprite(harness.quad, Vector2F(0.0f, 0.0f));

	const std::vector<RecordedSprite> sprites = harness.end();
	REQUIRE(sprites.size() == 3);
	CHECK(sprites[0].corners[0].position == Vector2F(4.0f, 5.0f));
	CHECK(sprites[0].corners[3].position == Vector2F(20.0f, 17.0f));
	CHECK(sprites[1].corners[0].position == Vector2F(10.0f, 20.0f));
	CHECK(sprites[1].corners[3].position == Vector2F(12.0f, 22.0f));
	CHECK(sprites[1].corners[0].colour == Colour::red);

	const RenderFrameStats stats = renderer.frame_stats();
	CHECK(stats.views_submitted == 2u);
	CHECK(stats.sprite_quads == 3u);
	CHECK(stats.primitive_triangles == 1u);
	CHECK(stats.filter_changes == 1u);
	CHECK(stats.clip_changes == 2u);
	CHECK(stats.target_switches == 2u);
	CHECK(stats.draw_calls == 4u);

	renderer.end_frame();
	renderer.begin_frame();
	const RenderFrameStats reset_stats = renderer.frame_stats();
	CHECK(reset_stats.views_submitted == 0u);
	CHECK(reset_stats.draw_calls == 0u);
	CHECK(reset_stats.sprite_quads == 0u);
	CHECK(reset_stats.primitive_triangles == 0u);
	CHECK(reset_stats.clip_changes == 0u);
	CHECK(reset_stats.filter_changes == 0u);
	CHECK(reset_stats.target_switches == 0u);
	renderer.submit();
	renderer.end_frame();
}
