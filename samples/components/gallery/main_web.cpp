// The components gallery in a browser: main.cpp's twin for the web build,
// chosen in this folder's CMakeLists.txt so that neither file carries the
// other platform.
//
// What differs is the platform's, as in the collision sample's main_web.cpp:
// a failure goes to the console and to the page's Module.onError rather than
// to a message box, and the Application is a static rather than a local,
// because in a browser run() does not return (Application::run says why).

#include "samples/components/gallery/gallery_state.h"

#include "engine/app/run_app.h"
#include "engine/render/text_encoding.h"
#include "samples/sample_web.h"

#include <cstdio>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

using namespace components;
using namespace labrador;

int main()
{
	// main.cpp's options, less the window class and the title, which the
	// page owns.
	ApplicationOptions options;
	options.view_capacity = 1;
	options.max_threads = 1;

	return run_app(std::move(options),
		[](Application& app) -> std::unique_ptr<State>
		{
			// Each status line to the console, where the page test's input
			// script reads what a click, a tap or a drag changed.
			return std::make_unique<GalleryState>(&app,
				[](const std::wstring& text)
				{
					std::printf("Components: %s\n", narrow(text).c_str());
				},
				[](const std::wstring& text)
				{
					std::printf("Components label: %s\n", narrow(text).c_str());
				});
		},
		"./manifest.json",
		[](std::string_view message)
		{
			samples::report_web_error("ComponentsGallery", message);
		});
}
