#include <doctest/doctest.h>

#include "engine/render/camera.h"
#include "engine/render/viewport.h"
#include "engine/math/rectanglef.h"
#include "engine/math/vector2f.h"
#include "engine/math/vector2i.h"

#include <cmath>
#include <limits>
#include <stdexcept>

using labrador::Camera;
using labrador::Viewport;
using labrador::RectangleF;
using labrador::Vector2F;
using labrador::Vector2I;

namespace
{
	// What `viewport` actually shows of the world, under `camera` - the
	// inverse of Camera::calculate_view_rectangle, and what the caller of
	// frame() cares about: not the numbers in the camera, but the region they
	// put on screen. It forwards to Camera::visible_rectangle so the cases
	// below read as questions about the screen.
	RectangleF shown(const Camera& camera, const Viewport& viewport)
	{
		return camera.visible_rectangle(viewport);
	}

	bool contains(const RectangleF& outer, const RectangleF& inner)
	{
		return inner.x >= outer.x - 0.01f &&
			inner.y >= outer.y - 0.01f &&
			inner.x + inner.width <= outer.x + outer.width + 0.01f &&
			inner.y + inner.height <= outer.y + outer.height + 0.01f;
	}
}

TEST_SUITE("Camera::frame")
{
	TEST_CASE("a matching aspect is shown exactly, with no slack")
	{
		const Viewport screen(RectangleF(0.0f, 0.0f, 1920.0f, 1080.0f));
		const RectangleF world(0.0f, 4000.0f, 3840.0f, 2160.0f);

		const Camera camera = Camera::frame(world, screen);

		CHECK(camera.scale == doctest::Approx(0.5f));
		CHECK(camera.translation.x == doctest::Approx(0.0f));
		CHECK(camera.translation.y == doctest::Approx(4000.0f));

		const RectangleF visible = shown(camera, screen);
		CHECK(visible.width == doctest::Approx(3840.0f));
		CHECK(visible.height == doctest::Approx(2160.0f));
	}

	TEST_CASE("the height is read, not derived from the width")
	{
		// This is the defect the whole function was rewritten for. The old
		// form set scale = world.width / view.width and never looked at
		// world.height, so these two - same width, one twice as tall - came
		// out as the same camera.
		const Viewport screen(RectangleF(0.0f, 0.0f, 1920.0f, 1080.0f));

		const Camera wide = Camera::frame(RectangleF(0.0f, 0.0f, 6000.0f,
			1000.0f), screen);
		const Camera tall = Camera::frame(RectangleF(0.0f, 0.0f, 6000.0f,
			6000.0f), screen);

		CHECK(wide.scale != doctest::Approx(tall.scale));

		// The tall one is the one the height has to constrain: 6000 wide into
		// 1920 would be 0.32, but 6000 tall into 1080 is 0.18, and the smaller
		// is the one that fits.
		CHECK(tall.scale == doctest::Approx(1080.0f / 6000.0f));
		CHECK(wide.scale == doctest::Approx(1920.0f / 6000.0f));
	}

	TEST_CASE("everything asked for is visible, whichever axis is tight")
	{
		const Viewport screen(RectangleF(0.0f, 0.0f, 1920.0f, 1080.0f));

		const RectangleF letterboxed(-100.0f, 3800.0f, 6200.0f, 3300.0f);
		const RectangleF pillarboxed(1000.0f, 0.0f, 500.0f, 4000.0f);

		CHECK(contains(shown(Camera::frame(letterboxed, screen), screen),
			letterboxed));
		CHECK(contains(shown(Camera::frame(pillarboxed, screen), screen),
			pillarboxed));
	}

	TEST_CASE("the surplus is split evenly, so the request stays centred")
	{
		const Viewport screen(RectangleF(0.0f, 0.0f, 1000.0f, 1000.0f));

		// Half as tall as it is wide, into a square: the vertical surplus is
		// the whole difference, and half of it goes above.
		const RectangleF world(0.0f, 0.0f, 400.0f, 200.0f);
		const RectangleF visible = shown(Camera::frame(world, screen), screen);

		CHECK(visible.width == doctest::Approx(400.0f));
		CHECK(visible.height == doctest::Approx(400.0f));
		CHECK(visible.x == doctest::Approx(0.0f));
		CHECK(visible.y == doctest::Approx(-100.0f));

		const float top_slack = world.y - visible.y;
		const float bottom_slack =
			(visible.y + visible.height) - (world.y + world.height);
		CHECK(top_slack == doctest::Approx(bottom_slack));
	}

	TEST_CASE("a degenerate extent throws instead of returning an infinity")
	{
		const Viewport screen(RectangleF(0.0f, 0.0f, 1920.0f, 1080.0f));
		const Viewport nothing(RectangleF(0.0f, 0.0f, 0.0f, 0.0f));

		CHECK_THROWS_AS(Camera::frame(RectangleF(0.0f, 0.0f, 0.0f, 100.0f),
			screen), std::invalid_argument);
		CHECK_THROWS_AS(Camera::frame(RectangleF(0.0f, 0.0f, 100.0f, 0.0f),
			screen), std::invalid_argument);
		CHECK_THROWS_AS(Camera::frame(RectangleF(0.0f, 0.0f, 100.0f, 100.0f),
			nothing), std::invalid_argument);
	}

	TEST_CASE("a non-finite rectangle or viewport throws instead of a NaN camera")
	{
		const float nan = std::numeric_limits<float>::quiet_NaN();
		const float infinity = std::numeric_limits<float>::infinity();
		const Viewport screen(RectangleF(0.0f, 0.0f, 1920.0f, 1080.0f));

		CHECK_THROWS_AS(Camera::frame(RectangleF(0.0f, 0.0f, nan, 100.0f),
			screen), std::invalid_argument);
		CHECK_THROWS_AS(Camera::frame(RectangleF(0.0f, 0.0f, 100.0f, nan),
			screen), std::invalid_argument);
		CHECK_THROWS_AS(Camera::frame(RectangleF(nan, 0.0f, 100.0f, 100.0f),
			screen), std::invalid_argument);
		CHECK_THROWS_AS(Camera::frame(RectangleF(0.0f, infinity, 100.0f,
			100.0f), screen), std::invalid_argument);

		// An infinite world would otherwise give 1920 / inf, a zero scale.
		CHECK_THROWS_AS(Camera::frame(RectangleF(0.0f, 0.0f, infinity,
			100.0f), screen), std::invalid_argument);
		CHECK_THROWS_AS(Camera::frame(RectangleF(0.0f, 0.0f, 100.0f,
			infinity), screen), std::invalid_argument);

		const RectangleF world(0.0f, 0.0f, 100.0f, 100.0f);
		CHECK_THROWS_AS(Camera::frame(world,
			Viewport(0.0f, 0.0f, nan, 1080.0f)), std::invalid_argument);
		CHECK_THROWS_AS(Camera::frame(world,
			Viewport(0.0f, 0.0f, 1920.0f, infinity)), std::invalid_argument);
	}

	TEST_CASE("a scale outside float's range throws instead of zero or infinity")
	{
		const float largest = std::numeric_limits<float>::max();
		const float smallest = std::numeric_limits<float>::denorm_min();

		// A finite world far wider than the pane: 1e-10 / max is below the
		// smallest subnormal and rounds to a zero scale.
		CHECK_THROWS_AS(Camera::frame(RectangleF(0.0f, 0.0f, largest, largest),
			Viewport(0.0f, 0.0f, 1e-10f, 1e-10f)), std::invalid_argument);

		// A finite world far narrower than the pane: 1920 / denorm_min
		// overflows to an infinite scale.
		CHECK_THROWS_AS(Camera::frame(RectangleF(0.0f, 0.0f, smallest,
			smallest), Viewport(0.0f, 0.0f, 1920.0f, 1080.0f)),
			std::invalid_argument);
	}

	TEST_CASE("a camera from frame has a finite, positive scale")
	{
		const Camera camera = Camera::frame(
			RectangleF(-100.0f, 4300.0f, 6200.0f, 2800.0f),
			Viewport(0.0f, 0.0f, 1920.0f, 1080.0f));

		CHECK(camera.scale > 0.0f);
		CHECK(std::isfinite(camera.scale));
		CHECK(std::isfinite(camera.translation.x));
		CHECK(std::isfinite(camera.translation.y));
	}

	TEST_CASE("framing round-trips through calculate_view_rectangle")
	{
		const Viewport screen(RectangleF(0.0f, 0.0f, 1920.0f, 1080.0f));
		const RectangleF world(-100.0f, 4300.0f, 6200.0f, 2800.0f);

		const Camera camera = Camera::frame(world, screen);
		const RectangleF on_screen = camera.calculate_view_rectangle(world);

		// It lands inside the pane, and on the tight axis it fills it.
		CHECK(on_screen.x >= -0.01f);
		CHECK(on_screen.y >= -0.01f);
		CHECK(on_screen.width == doctest::Approx(1920.0f));
		CHECK(on_screen.width <= screen.width + 0.01f);
		CHECK(on_screen.height <= screen.height + 0.01f);
	}

	TEST_CASE("the in-place calculate_view_rectangle matches the returning form")
	{
		const Camera camera(Vector2F(-40.0f, 25.0f), 0.75f);
		const RectangleF world(12.5f, -8.0f, 300.0f, 120.0f);

		RectangleF in_place = world;
		camera.calculate_view_rectangle(in_place);

		CHECK(in_place == camera.calculate_view_rectangle(world));
		CHECK(in_place == RectangleF(39.375f, -24.75f, 225.0f, 90.0f));
	}

	TEST_CASE("visible_rectangle is the inverse of calculate_view_rectangle")
	{
		const Viewport screen(RectangleF(0.0f, 0.0f, 1920.0f, 1080.0f));

		SUBCASE("a rectangle taken through both transforms comes back")
		{
			const Camera camera(Vector2F(500.0f, 300.0f), 2.0f);
			const RectangleF visible = camera.visible_rectangle(screen);

			// Push the visible region forward and it should be exactly the
			// pane, at the origin.
			const RectangleF on_screen =
				camera.calculate_view_rectangle(visible);

			CHECK(on_screen.x == doctest::Approx(0.0f));
			CHECK(on_screen.y == doctest::Approx(0.0f));
			CHECK(on_screen.width == doctest::Approx(screen.width));
			CHECK(on_screen.height == doctest::Approx(screen.height));
		}

		SUBCASE("zooming out shows MORE of the world, not less")
		{
			// The direction the multiply got backwards. This is the case
			// Camera::frame produces for any world larger than its pane, and
			// the one a cull is built on.
			const Camera zoomed_out(Vector2F::zero, 0.5f);
			const Camera zoomed_in(Vector2F::zero, 2.0f);

			CHECK(zoomed_out.visible_rectangle(screen).width >
				zoomed_in.visible_rectangle(screen).width);

			CHECK(zoomed_out.visible_rectangle(screen).width ==
				doctest::Approx(screen.width * 2.0f));
		}

		SUBCASE("a framed camera sees exactly what it was asked to frame")
		{
			// 6000 world units into 1080 pixels is a scale of 0.18, where
			// multiplying reported a visible region 31 times too small in each
			// axis - so a scene culling against it discarded almost everything
			// that was on screen.
			const RectangleF world(0.0f, 0.0f, 6000.0f, 6000.0f);
			const RectangleF visible =
				Camera::frame(world, screen).visible_rectangle(screen);

			CHECK(visible.height == doctest::Approx(6000.0f));
			CHECK(visible.width >= 6000.0f);
			CHECK(contains(visible, world));
		}

		SUBCASE("a zero scale is refused rather than divided by")
		{
			const Camera blind(Vector2F::zero, 0.0f);

			CHECK_THROWS_AS(blind.visible_rectangle(screen),
				std::invalid_argument);
		}

		SUBCASE("a non-finite scale is refused rather than divided by")
		{
			const Camera not_a_number(Vector2F::zero,
				std::numeric_limits<float>::quiet_NaN());
			const Camera infinite(Vector2F::zero,
				std::numeric_limits<float>::infinity());

			CHECK_THROWS_AS(not_a_number.visible_rectangle(screen),
				std::invalid_argument);
			CHECK_THROWS_AS(infinite.visible_rectangle(screen),
				std::invalid_argument);
		}

		SUBCASE("non-finite viewport extents are refused and negative extents clamp to zero")
		{
			const Camera camera(Vector2F(10.0f, 20.0f), 2.0f);
			CHECK_THROWS_AS(camera.visible_rectangle(Viewport(0.0f, 0.0f,
				std::numeric_limits<float>::quiet_NaN(), 100.0f)),
				std::invalid_argument);
			CHECK_THROWS_AS(camera.visible_rectangle(Viewport(0.0f, 0.0f,
				100.0f, std::numeric_limits<float>::infinity())),
				std::invalid_argument);
			const RectangleF clamped = camera.visible_rectangle(
				Viewport(0.0f, 0.0f, -50.0f, -20.0f));
			CHECK(clamped.x == 10.0f);
			CHECK(clamped.y == 20.0f);
			CHECK(clamped.width == 0.0f);
			CHECK(clamped.height == 0.0f);
		}
	}
}

TEST_SUITE("Camera::world_position")
{
	TEST_CASE("world_position is the inverse of calculate_view_position")
	{
		SUBCASE("the identity camera over the whole buffer answers the pixel")
		{
			const Viewport buffer(0.0f, 0.0f, 1280.0f, 720.0f);
			const Vector2F world =
				Camera::default_camera.world_position(Vector2I(37, 501), buffer);

			CHECK(world.x == 37.0f);
			CHECK(world.y == 501.0f);
		}

		SUBCASE("a world point drawn at a pixel comes back from that pixel")
		{
			// The right-hand pane of a split screen, panned and zoomed. The
			// view position is relative to the pane, so the buffer pixel is
			// the pane's origin plus it.
			const Viewport pane(640.0f, 0.0f, 640.0f, 720.0f);
			const Camera camera(Vector2F(1000.0f, -200.0f), 2.0f);
			const Vector2F world(1100.0f, -150.0f);
			const Vector2F view = camera.calculate_view_position(world);
			REQUIRE(view.x == 200.0f);
			REQUIRE(view.y == 100.0f);

			const Vector2F back =
				camera.world_position(Vector2I(840, 100), pane);
			CHECK(back.x == world.x);
			CHECK(back.y == world.y);
		}

		SUBCASE("zoomed out, a pixel covers more than one world unit")
		{
			const Viewport buffer(0.0f, 0.0f, 1920.0f, 1080.0f);
			const Camera camera(Vector2F::zero, 0.25f);

			CHECK(camera.world_position(Vector2I(10, 20), buffer).x == 40.0f);
			CHECK(camera.world_position(Vector2I(10, 20), buffer).y == 80.0f);
		}

		SUBCASE("a pane off a whole pixel starts where the backends draw it")
		{
			// pixel_rect truncates the edge, so this pane's first pixel is
			// 100, not 100.75, and a draw at its view origin lands there.
			const Viewport pane(100.75f, 50.5f, 300.0f, 200.0f);
			const Vector2F world =
				Camera::default_camera.world_position(Vector2I(100, 50), pane);

			CHECK(world.x == 0.0f);
			CHECK(world.y == 0.0f);
		}

		SUBCASE("a pixel outside the pane is not clipped to it")
		{
			const Viewport pane(640.0f, 0.0f, 640.0f, 720.0f);
			const Vector2F world =
				Camera::default_camera.world_position(Vector2I(0, 0), pane);

			CHECK(world.x == -640.0f);
			CHECK(world.y == 0.0f);
		}

		SUBCASE("a zero scale throws rather than divide by it")
		{
			const Camera blind(Vector2F::zero, 0.0f);
			CHECK_THROWS_AS(
				blind.world_position(Vector2I(1, 1), Viewport(0, 0, 10, 10)),
				std::invalid_argument);
		}

		SUBCASE("a non-finite scale throws rather than divide by it")
		{
			const Camera not_a_number(Vector2F::zero,
				std::numeric_limits<float>::quiet_NaN());
			const Camera infinite(Vector2F::zero,
				-std::numeric_limits<float>::infinity());
			const Viewport pane(0.0f, 0.0f, 10.0f, 10.0f);

			CHECK_THROWS_AS(not_a_number.world_position(Vector2I(1, 1), pane),
				std::invalid_argument);
			CHECK_THROWS_AS(infinite.world_position(Vector2I(1, 1), pane),
				std::invalid_argument);
		}
	}
}

TEST_SUITE("Camera scale contract")
{
	TEST_CASE("every transform refuses invalid scales when consumed")
	{
		const Viewport pane(0.0f, 0.0f, 100.0f, 80.0f);
		const RectangleF world(10.0f, 20.0f, 30.0f, 40.0f);
		for (const float scale : { 0.0f, -0.0f, -1.0f,
			std::numeric_limits<float>::quiet_NaN(),
			std::numeric_limits<float>::infinity(),
			-std::numeric_limits<float>::infinity() })
		{
			CAPTURE(scale);
			Camera mutated;
			mutated.scale = scale;
			for (const Camera& camera : { Camera(Vector2F::zero, scale),
				Camera(0.0f, 0.0f, scale), Camera(pane, scale), mutated })
			{
				CHECK_THROWS_WITH_AS(camera.calculate_view_rectangle(world),
					"Camera::calculate_view_rectangle: the camera's scale must be finite and positive",
					std::invalid_argument);
				RectangleF in_place = world;
				CHECK_THROWS_AS(camera.calculate_view_rectangle(in_place),
					std::invalid_argument);
				CHECK(in_place == world);
				CHECK_THROWS_WITH_AS(camera.calculate_view_position(Vector2F(1, 2)),
					"Camera::calculate_view_position: the camera's scale must be finite and positive",
					std::invalid_argument);
				CHECK_THROWS_WITH_AS(camera.calculate_view_scale(2.0f),
					"Camera::calculate_view_scale: the camera's scale must be finite and positive",
					std::invalid_argument);
				CHECK_THROWS_WITH_AS(camera.visible_rectangle(pane),
					"Camera::visible_rectangle: the camera's scale must be finite and positive",
					std::invalid_argument);
				CHECK_THROWS_WITH_AS(camera.world_position(Vector2I(1, 2), pane),
					"Camera::world_position: the camera's scale must be finite and positive",
					std::invalid_argument);
			}
		}
	}

	TEST_CASE("positive scales preserve the forward and inverse transforms")
	{
		const Viewport pane(0.0f, 0.0f, 100.0f, 80.0f);
		for (const float scale : { 0.25f, 1.0f, 4.0f })
		{
			const Camera camera(10.0f, 20.0f, scale);
			CHECK(camera.calculate_view_position(Vector2F(18.0f, 32.0f)) ==
				Vector2F(8.0f * scale, 12.0f * scale));
			CHECK(camera.calculate_view_scale(3.0f) == 3.0f * scale);
			CHECK(camera.visible_rectangle(pane) ==
				RectangleF(10.0f, 20.0f, 100.0f / scale, 80.0f / scale));
			CHECK(camera.world_position(Vector2I(8, 12), pane) ==
				Vector2F(10.0f + 8.0f / scale, 20.0f + 12.0f / scale));
		}
	}
}
