#include <doctest/doctest.h>

#include "engine/render/device_unavailable.h"
#include "engine/render/renderer.h"
#include "tests/render/test_window.h"

#include <SDL3/SDL_init.h>
#include <SDL3/SDL_video.h>

#include <stdexcept>

using labrador::RenderDeviceInfo;
using labrador::Renderer;

TEST_CASE("SDL3 GL context rejects null and non-OpenGL windows with invalid_argument")
{
	Renderer renderer;
	CHECK_THROWS_AS(renderer.create_device(nullptr, 64, 64, 1),
		std::invalid_argument);

	REQUIRE(SDL_InitSubSystem(SDL_INIT_VIDEO));
	struct VideoGuard
	{
		~VideoGuard() { SDL_QuitSubSystem(SDL_INIT_VIDEO); }
	} video_guard;
	SDL_Window* plain = SDL_CreateWindow("non-gl test", 64, 64,
		SDL_WINDOW_HIDDEN);
	struct WindowGuard
	{
		SDL_Window* window = nullptr;
		~WindowGuard() { if (window != nullptr) SDL_DestroyWindow(window); }
	} window_guard{ plain };
	REQUIRE(plain != nullptr);
	CHECK_THROWS_AS(renderer.create_device(plain, 64, 64, 1),
		std::invalid_argument);
}

TEST_CASE("SDL3 GL context reports present mode and tracks set_vsync transitions")
{
	render_tests::TestWindow window(64, 64);
	Renderer renderer;
	renderer.set_vsync(true);
	renderer.create_device(window.handle(), 64, 64, 1);

	const RenderDeviceInfo& initial = renderer.device_info();
	CHECK(initial.backend == "gl");
	CHECK(initial.present_mode == "sdl_gl_swap_interval");
	REQUIRE(initial.requested_swap_interval.has_value());
	CHECK(*initial.requested_swap_interval == 1);

	renderer.set_vsync(false);
	CHECK_FALSE(renderer.vsync());
	renderer.begin_frame();
	renderer.submit();
	renderer.end_frame();
	REQUIRE(renderer.device_info().requested_swap_interval.has_value());
	CHECK(*renderer.device_info().requested_swap_interval == 0);

	renderer.set_vsync(true);
	CHECK(renderer.vsync());
	renderer.begin_frame();
	renderer.submit();
	renderer.end_frame();
	REQUIRE(renderer.device_info().requested_swap_interval.has_value());
	CHECK(*renderer.device_info().requested_swap_interval == 1);
}

TEST_CASE("SDL3 GL context rejects insufficient GL attributes with RenderDeviceUnavailable")
{
	REQUIRE(SDL_InitSubSystem(SDL_INIT_VIDEO));
	struct VideoGuard
	{
		~VideoGuard() { SDL_QuitSubSystem(SDL_INIT_VIDEO); }
	} video_guard;

	SDL_GL_ResetAttributes();
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 0);
	SDL_Window* window = SDL_CreateWindow("bad gl attrs", 64, 64,
		SDL_WINDOW_HIDDEN | SDL_WINDOW_OPENGL);
	struct WindowGuard
	{
		SDL_Window* window = nullptr;
		~WindowGuard()
		{
			if (window != nullptr) { SDL_DestroyWindow(window); }
			SDL_GL_ResetAttributes();
		}
	} window_guard{ window };
	REQUIRE(window != nullptr);

	Renderer renderer;
	CHECK_THROWS_AS(renderer.create_device(window, 64, 64, 1),
		labrador::RenderDeviceUnavailable);
}
