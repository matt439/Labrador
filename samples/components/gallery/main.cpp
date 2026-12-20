// The components gallery on Windows: one screen showing every component in
// this folder, so each can be seen and tried before it is copied.

#include "samples/components/gallery/gallery_state.h"

#include "engine/app/run_app.h"

#if defined(_WIN32)
#include <Windows.h>
#endif

#include <cstdio>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

using namespace components;
using namespace labrador;

namespace
{
	int run_gallery()
	{
		ApplicationOptions options;
		options.window_class_name = L"ComponentsGalleryWindow";
		options.window_title = L"Labrador - components";
		options.view_capacity = 1;
		options.max_threads = 1;

		return run_app(std::move(options),
			[](Application& app) -> std::unique_ptr<State>
			{
				return std::make_unique<GalleryState>(&app);
			},
			"./manifest.json",
			[](std::string_view message)
			{
				const std::string text(message);
				std::fprintf(stderr, "ComponentsGallery: %s\n", text.c_str());
#if defined(_WIN32)
				MessageBoxA(nullptr, text.c_str(), "ComponentsGallery failure",
					MB_OK | MB_ICONERROR);
#endif
			});
	}
}

#if defined(_WIN32)
int WINAPI wWinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPWSTR, _In_ int)
{
	return run_gallery();
}
#else
int main()
{
	return run_gallery();
}
#endif
