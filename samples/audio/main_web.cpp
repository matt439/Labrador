// The audio sample in a browser: main.cpp's twin for the web build, chosen in
// this folder's CMakeLists.txt so that neither file carries the other
// platform.
//
// The sound board, its state and its content are the same files. Three things
// differ, and each is the platform's. A failure goes to stderr, which is the
// browser console, and to the page's Module.onError, because there is no
// message box. There is no --smoke-test, because a page has no command line:
// AudioSampleTests runs the same lifecycle against the same bank under Node in
// this build. And the Application is a static rather than a local, because in
// a browser run() does not return (Application::run says why).
//
// A page makes no sound before the person has pressed a key, clicked or
// touched it, and that is the Web Audio backend's to handle rather than this
// file's: engine/audio/audio_device.h states what a caller is told meanwhile.

#include "engine/app/run_app.h"
#include "samples/audio/audio_state.h"
#include "samples/sample_web.h"

#include <memory>
#include <string_view>
#include <utility>

using namespace labrador;

int main()
{
	// main.cpp's options, less the window class and title, which a
	// browser does not read: the page owns its title.
	ApplicationOptions options;
	options.view_capacity = 1;
	options.max_threads = 1;

	return run_app(std::move(options),
		[](Application& app) -> std::unique_ptr<State>
		{
			return std::make_unique<audio::AudioState>(&app);
		},
		"./manifest.json",
		[](std::string_view message)
		{
			samples::report_web_error("AudioSample", message);
		});
}
