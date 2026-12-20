// The local multiplayer sample in a browser: main.cpp's twin for the web
// build, chosen in this folder's CMakeLists.txt so that neither file carries
// the other platform.
//
// The arena, both players and both views are the same files. Three things
// differ, and each is the platform's. A failure goes to stderr, which is the
// browser console, and to the page's Module.onError, because there is no
// message box. There is no --smoke-test, because a page has no command line,
// and LocalMultiplayerTests already checks the arena headlessly in this
// build. And the Application is a static rather than a local, because in a
// browser run() does not return (Application::run says why).

#include "engine/app/run_app.h"
#include "samples/local_multiplayer/join_state.h"
#include "samples/sample_web.h"

#include <algorithm>
#include <memory>
#include <string_view>
#include <utility>

using namespace labrador;

int main()
{
	// main.cpp's options, less the window class and title, which a
	// browser does not read: the page owns its title.
	ApplicationOptions options;
	options.resolution = ScreenResolution::s_1280_720;
	options.view_capacity = 2;
	// The same request main.cpp makes. A browser build's pool is serial
	// (core/thread_pool.h), so the two views still go to Scene::draw as
	// slices of work, and each slice runs inside add_task in turn.
	options.max_threads = std::min(2, default_thread_count());

	return run_app(std::move(options),
		[](Application& app) -> std::unique_ptr<State>
		{
			return std::make_unique<multiplayer::JoinState>(&app);
		},
		"./manifest.json",
		[](std::string_view message)
		{
			samples::report_web_error("LocalMultiplayerSample", message);
		});
}
