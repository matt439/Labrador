// LineSweeper in a browser: main.cpp's twin for the web build, chosen in this
// folder's CMakeLists.txt so that neither file carries the other platform.
//
// Ordinary play is the same - the same options, first state and
// content, packed into the module rather than copied beside an executable -
// and two things differ, both of them the platform's. A failure has no
// message box to go to, so it goes to stderr, which is the browser console,
// and to the page's Module.onError if the page gave one. And the Application
// is a static rather than a local, because in a browser run() does not
// return (Application::run says why).
//
// The platform's reduced-motion preference is asked once, before the match, and a
// player who has set it gets a calmer particle field (particles.h, Motion).
// The palette the match is drawn in is logged when the match starts and each
// time the pause menu closes on a new one (palette.h).
//
// The development build alone includes an opt-in pacing observer and full-well
// fixture, enabled by its pre-js query flag. The packaged module compiles this
// entry without that code; default development play also starts PlayState.

#include "engine/app/application.h"
#include "engine/app/motion_preference.h"
#include "samples/linesweeper/states/play_state.h"
#if defined(LABRADOR_DEVELOPMENT_TEST_INPUT)
#include "samples/linesweeper/presentation/arrangement.h"
#endif
#if defined(LABRADOR_DEVELOPMENT_PACING)
#include "samples/linesweeper/web/pacing_observer.h"
#include "samples/linesweeper/web/pacing_state.h"
#endif

#include <emscripten/emscripten.h>

#include <cstdio>
#include <exception>
#include <memory>
#include <utility>
using namespace labrador;

EM_JS_DEPS(linesweeper_main, "$UTF8ToString");

// One console line per palette the match is drawn in, which is what a page
// test reads to know the pause menu's COLOURS row reached the match.
EM_JS(void, linesweeper_log_palette, (const char* label), {
	console.info("LineSweeper: palette " + UTF8ToString(label));
});

EM_JS(void, linesweeper_tell_page_error, (const char* message), {
	if (typeof Module.onError === "function") {
		Module.onError(UTF8ToString(message));
	}
});

namespace
{
	void report_palette(linesweeper::Palette palette)
	{
		linesweeper_log_palette(linesweeper::palette_label(palette));
	}

	// Set once the Application can quit, for the page's bridge below.
	Application* running = nullptr;
}

// The packaged page's way to end a game it can no longer show - a graphics
// context that never came back - before it mounts a fresh one: the quit the
// pause menu's QUIT row makes, so onQuit follows and the instance releases
// itself. Before the game is up there is nothing to quit.
extern "C" EMSCRIPTEN_KEEPALIVE void linesweeper_quit()
{
	if (running != nullptr)
	{
		running->quit();
	}
}

#if defined(LABRADOR_DEVELOPMENT_TEST_INPUT)
// The pointer-page driver supplies board-space points, then dispatches real
// browser touch input at the corresponding client pixel. No input or target
// policy is changed by this development-only observation.
EM_JS(void, linesweeper_test_store_pointer_point, (double x, double y), {
	Module["labradorTestPointerPoint"] = { x, y };
});

extern "C" EMSCRIPTEN_KEEPALIVE void linesweeper_test_map_pointer(float x, float y)
{
	if (running != nullptr)
	{
		const linesweeper::Arrangement view = linesweeper::arrange(
			running->resolution_manager()->resolution_vec());
		const Vector2F point = view.camera.calculate_view_position(Vector2F(x, y));
		linesweeper_test_store_pointer_point(point.x, point.y);
	}
}

extern "C" EMSCRIPTEN_KEEPALIVE int linesweeper_test_stack_depth()
{
	return running != nullptr ? running->depth() : 0;
}
#endif

int main()
{
	try
	{
		// main.cpp's options, less the window class and title, which a
		// browser does not read: the page owns its title.
		ApplicationOptions options;
		options.resolution = ScreenResolution::s_1280_720;
		options.view_capacity = 1;

		// PINNED, AND THE RULES DEPEND ON IT, as main.cpp says at length:
		// every duration in the rules is a count of ticks at this rate.
		options.target_fps = 60;

		// NOT A LOCAL. run() hands the loop to the browser and unwinds this
		// stack before the first frame, destructors included, so the
		// Application has to outlive main. A static does, and is never
		// destroyed: after a quit it releases its states and services
		// itself (engine/app/APPLICATION.md#7), and the page drops
		// the instance.
		static Application app(std::move(options));
		app.initialize();

		// The content is packed into the root of the module's file system,
		// which is what a relative path resolves against in a browser
		// (engine/app/content_root.h).
		app.load_manifest("./manifest.json");

#if defined(LABRADOR_DEVELOPMENT_PACING)
		const linesweeper::PacingMode pacing = linesweeper::pacing_mode();
		static linesweeper::PacingSnapshot pacing_snapshot;
		if (pacing != linesweeper::PacingMode::disabled)
		{
			linesweeper::observe_pacing(app, pacing_snapshot);
		}
		if (pacing == linesweeper::PacingMode::top_out ||
			pacing == linesweeper::PacingMode::top_out_frozen)
		{
			return app.run(std::make_unique<linesweeper::PacingState>(&app,
				&pacing_snapshot, pacing == linesweeper::PacingMode::top_out_frozen));
		}
#endif
		const linesweeper::Motion motion =
			linesweeper::motion_for_preference(prefers_reduced_motion());
		std::printf("LineSweeper: motion %s (platform preference)\n",
			motion == linesweeper::Motion::reduced ? "reduced" : "full");
		running = &app;
		return app.run(std::make_unique<linesweeper::PlayState>(&app, motion,
			report_palette));
	}
	catch (const std::exception& error)
	{
		running = nullptr;
		// T6 on a web page: the reason, where the player can see it.
		std::fprintf(stderr, "startup failure: %s\n", error.what());
		linesweeper_tell_page_error(error.what());
		return 1;
	}
}
