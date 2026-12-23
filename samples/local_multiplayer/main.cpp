#include "engine/app/run_app.h"
#include "samples/local_multiplayer/join_state.h"
#include "samples/local_multiplayer/play_state.h"
#include "samples/sample_cli.h"
#ifdef LOCAL_MULTIPLAYER_CAPTURE
#include "tools/linesweeper_capture/png_file.h"
#endif

#if defined(_WIN32)
#include <Windows.h>
#endif

#include <algorithm>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace labrador;

namespace
{
	// The smoke-test frame --capture writes: the fifteenth, which the README's
	// Verification section names.
	[[maybe_unused]] constexpr int capture_tick = 14;

	int run_local_multiplayer(const std::vector<std::filesystem::path>& arguments)
	{
		bool smoke_test = false;
		try
		{
			smoke_test = !arguments.empty() && arguments[0] == "--smoke-test";
			std::filesystem::path capture_path;
			if (smoke_test && arguments.size() == 3 && arguments[1] == "--capture")
			{
				if (arguments[2].empty()) throw std::invalid_argument("Capture path must not be empty");
				capture_path = arguments[2];
#ifndef LOCAL_MULTIPLAYER_CAPTURE
#if !defined(_WIN32)
				throw std::invalid_argument("Pixel capture is only supported on Windows");
#else
				throw std::invalid_argument("The null renderer cannot capture pixels");
#endif
#endif
			}
			else if (!arguments.empty() && !(smoke_test && arguments.size() == 1))
			{
				throw std::invalid_argument("usage: LocalMultiplayerSample [--smoke-test [--capture path.png]]");
			}
			ApplicationOptions options;
			options.window_class_name = L"LocalMultiplayerSampleWindow";
			options.window_title = L"Labrador - local multiplayer";
			options.resolution = ScreenResolution::s_1280_720;
			options.view_capacity = 2;
			options.max_threads = std::min(2, default_thread_count());
			options.visible = !smoke_test;
			options.vsync = !smoke_test;
			if (!smoke_test)
			{
				return run_app(std::move(options),
					[](Application& app) -> std::unique_ptr<State>
					{
						return std::make_unique<multiplayer::JoinState>(&app);
					},
					"./manifest.json",
					[](std::string_view message)
					{
						const std::string text(message);
						std::fprintf(stderr, "LocalMultiplayerSample: %s\n", text.c_str());
#if defined(_WIN32)
						MessageBoxA(nullptr, text.c_str(), "LocalMultiplayerSample failure",
							MB_OK | MB_ICONERROR);
#endif
					});
			}
			Application app(std::move(options));
			app.initialize();
			app.load_manifest("./manifest.json");

			multiplayer::PlayState state(&app, multiplayer::SmokeTest{});
			state.init();
			for (int tick = 0; tick < multiplayer::smoke_ticks; ++tick)
			{
				state.update(multiplayer::smoke_step_time);
				app.renderer()->begin_frame();
				state.draw(*app.renderer());
				app.renderer()->submit();
#ifdef LOCAL_MULTIPLAYER_CAPTURE
				if (tick == capture_tick && !capture_path.empty())
				{
					std::vector<unsigned char> pixels;
					app.renderer()->read_back_buffer(pixels);
					const labrador::Vector2F size = app.renderer()->back_buffer_size();
					capture::write_png(capture_path, static_cast<int>(size.x),
						static_cast<int>(size.y), pixels);
				}
#endif
				app.renderer()->end_frame();
			}
			state.verify_smoke_test();
			return 0;
		}
		catch (const std::exception& error)
		{
			std::fprintf(stderr, "LocalMultiplayerSample: %s\n", error.what());
#if defined(_WIN32)
			if (!smoke_test)
			{
				MessageBoxA(nullptr, error.what(), "LocalMultiplayerSample failure", MB_OK | MB_ICONERROR);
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
		for (const std::wstring& arg : samples::command_arguments())
		{
			arguments.emplace_back(arg);
		}
	}
	catch (const std::exception& error)
	{
		std::fprintf(stderr, "LocalMultiplayerSample: %s\n", error.what());
		MessageBoxA(nullptr, error.what(), "LocalMultiplayerSample failure", MB_OK | MB_ICONERROR);
		return 1;
	}
	return run_local_multiplayer(arguments);
}
#else
int main(int argc, char** argv)
{
	std::vector<std::filesystem::path> arguments;
	for (int index = 1; index < argc; ++index)
	{
		arguments.emplace_back(argv[index]);
	}
	return run_local_multiplayer(arguments);
}
#endif
