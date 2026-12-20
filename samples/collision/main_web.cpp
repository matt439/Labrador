// The collision sample in a browser: main.cpp's twin for the web build, chosen
// in this folder's CMakeLists.txt so that neither file carries the other
// platform.
//
// The arena, its bodies and the state that moves them are the same files.
// Three things differ, and each is the platform's. A failure goes to stderr,
// which is the browser console, and to the page's Module.onError, because
// there is no message box. There is no --smoke-test and no capture, because a
// page has no command line, and CollisionSampleTests already runs the arena
// headlessly in this build. And the Application is a static rather than a
// local, because in a browser run() does not return (Application::run says
// why).

#include "samples/collision/collision_state.h"

#include "engine/app/run_app.h"
#include "samples/sample_web.h"

#include <memory>
#include <string_view>
#include <utility>

using namespace collision;
using namespace labrador;

int main()
{
	// main.cpp's options, less the window class, the title and the
	// visibility, which a browser does not read: the page owns all three.
	ApplicationOptions options;
	options.view_capacity = 1;
	options.max_threads = 1;

	return run_app(std::move(options),
		[](Application& app) -> std::unique_ptr<State>
		{
			return std::make_unique<CollisionState>(&app, false);
		},
		"./manifest.json",
		[](std::string_view message)
		{
			samples::report_web_error("CollisionSample", message);
		});
}
