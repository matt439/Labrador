#include "samples/collision/collision_state.h"

#include "engine/app/application.h"
#ifdef COLLISION_SAMPLE_CAPTURE
#include "tools/linesweeper_capture/png_file.h"
#endif

#if defined(_WIN32)
#include <Windows.h>
#include <shellapi.h>
#endif

#include <cstdio>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace collision;
using namespace labrador;

namespace
{
#if defined(_WIN32)
	// The arguments after the program's name, split and unquoted as Windows
	// does it, so a capture path with a space in it arrives whole.
	std::vector<std::wstring> command_arguments()
	{
		int count = 0;
		const auto release = [](wchar_t** arguments) { LocalFree(arguments); };
		const std::unique_ptr<wchar_t*, decltype(release)> arguments(
			CommandLineToArgvW(GetCommandLineW(), &count), release);
		if (arguments == nullptr)
		{
			throw std::runtime_error("Could not read command-line arguments");
		}
		std::vector<std::wstring> result;
		for (int index = 1; index < count; ++index)
		{
			result.emplace_back(arguments.get()[index]);
		}
		return result;
	}
#endif

	int run_collision(const std::vector<std::filesystem::path>& arguments)
	{
		bool smoke_test = false;
		try
		{
			smoke_test = !arguments.empty() && arguments[0] == "--smoke-test";
			std::size_t next = 1;
			const bool show_outlines = smoke_test && arguments.size() > next &&
				arguments[next] == "--outlines";
			if (show_outlines) { ++next; }
			std::filesystem::path capture_path;
			if (smoke_test && arguments.size() == next + 2 && arguments[next] == "--capture")
			{
				if (arguments[next + 1].empty()) throw std::invalid_argument("Capture path must not be empty");
				capture_path = arguments[next + 1];
#ifndef COLLISION_SAMPLE_CAPTURE
				throw std::invalid_argument("The null renderer cannot capture pixels");
#endif
			}
			else if (!arguments.empty() && !(smoke_test && arguments.size() == next))
			{
				throw std::invalid_argument("usage: CollisionSample [--smoke-test [--outlines] [--capture path.png]]");
			}
			ApplicationOptions options;
			options.window_class_name = L"CollisionSampleWindow";
			options.window_title = L"Labrador - collision sample";
			options.view_capacity = 1;
			options.max_threads = 1;
			options.visible = !smoke_test;
			// The fixed-step route presents every frame without waiting for display refresh.
			options.vsync = !smoke_test;
			Application app(std::move(options));
			app.initialize();
			app.load_manifest("./manifest.json");
			if (smoke_test)
			{
				CollisionState state(&app, true, show_outlines);
				state.init();
				for (int tick = 0; tick < smoke_test_ticks; ++tick)
				{
					state.update(smoke_step_time);
					app.renderer()->begin_frame();
					state.draw(*app.renderer());
					app.renderer()->submit();
#ifdef COLLISION_SAMPLE_CAPTURE
					if (tick == smoke_route_ticks - 1 && !capture_path.empty())
					{
						std::vector<unsigned char> pixels;
						app.renderer()->read_back_buffer(pixels);
						const Vector2F size = app.renderer()->back_buffer_size();
						capture::write_png(capture_path, static_cast<int>(size.x),
							static_cast<int>(size.y), pixels);
					}
#endif
					app.renderer()->end_frame();
				}
				state.verify_smoke_test();
				return 0;
			}
			return app.run(std::make_unique<CollisionState>(&app, false));
		}
		catch (const std::exception& error)
		{
			std::fprintf(stderr, "CollisionSample: %s\n", error.what());
#if defined(_WIN32)
			if (!smoke_test)
			{
				MessageBoxA(nullptr, error.what(), "CollisionSample failure", MB_OK | MB_ICONERROR);
			}
#endif
			return 1;
		}
	}
}

#if defined(_WIN32)
int WINAPI wWinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE,
	_In_ LPWSTR, _In_ int)
{
	std::vector<std::filesystem::path> arguments;
	try
	{
		for (const std::wstring& arg : command_arguments())
		{
			arguments.emplace_back(arg);
		}
	}
	catch (const std::exception& error)
	{
		std::fprintf(stderr, "CollisionSample: %s\n", error.what());
		MessageBoxA(nullptr, error.what(), "CollisionSample failure", MB_OK | MB_ICONERROR);
		return 1;
	}
	return run_collision(arguments);
}
#else
int main(int argc, char** argv)
{
	std::vector<std::filesystem::path> arguments;
	for (int index = 1; index < argc; ++index)
	{
		arguments.emplace_back(argv[index]);
	}
	return run_collision(arguments);
}
#endif
