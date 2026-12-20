#include "samples/audio/audio_state.h"
#include "samples/audio/smoke_test.h"

#include "engine/app/run_app.h"
#include "engine/render/text_encoding.h"
#include "samples/sample_cli.h"

#if defined(_WIN32)
#include <Windows.h>
#endif

#include <cstdio>
#include <exception>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
	int run_audio_sample(const std::vector<std::string>& arguments)
	{
		bool smoke_test = false;
		try
		{
			smoke_test = !arguments.empty() && arguments[0] == "--smoke-test";
			if (!arguments.empty() && !(smoke_test && arguments.size() == 1))
			{
				throw std::invalid_argument("usage: AudioSample [--smoke-test]");
			}
			if (smoke_test)
			{
				audio::smoke_test();
				return 0;
			}
			labrador::ApplicationOptions options;
			options.window_class_name = L"AudioSampleWindowClass";
			options.window_title = L"Labrador - audio sample";
			options.view_capacity = 1;
			options.max_threads = 1;
			return labrador::run_app(std::move(options),
				[](labrador::Application& app) -> std::unique_ptr<labrador::State>
				{
					return std::make_unique<audio::AudioState>(&app);
				},
				"./manifest.json",
				[](std::string_view message)
				{
					const std::string text(message);
					std::fprintf(stderr, "AudioSample: %s\n", text.c_str());
#if defined(_WIN32)
					MessageBoxA(nullptr, text.c_str(), "AudioSample failure",
						MB_OK | MB_ICONERROR);
#endif
				});
		}
		catch (const std::exception& error)
		{
			std::fprintf(stderr, "AudioSample: %s\n", error.what());
#if defined(_WIN32)
			if (!smoke_test)
			{
				MessageBoxA(nullptr, error.what(), "AudioSample failure", MB_OK | MB_ICONERROR);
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
	std::vector<std::string> narrow;
	try
	{
		const std::vector<std::wstring> wide = samples::command_arguments();
		narrow.reserve(wide.size());
		for (const std::wstring& argument : wide)
		{
			narrow.push_back(labrador::narrow(argument));
		}
	}
	catch (const std::exception& error)
	{
		std::fprintf(stderr, "AudioSample: %s\n", error.what());
		MessageBoxA(nullptr, error.what(), "AudioSample failure", MB_OK | MB_ICONERROR);
		return 1;
	}
	return run_audio_sample(narrow);
}
#else
int main(int argc, char** argv)
{
	std::vector<std::string> arguments;
	for (int index = 1; index < argc; ++index)
	{
		arguments.emplace_back(argv[index]);
	}
	return run_audio_sample(arguments);
}
#endif
