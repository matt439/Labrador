#include "engine/app/application.h"
#include "samples/audio/audio_state.h"
#include "samples/audio/smoke_test.h"

#if defined(_WIN32)
#include <Windows.h>
#include <objbase.h>
#include <shellapi.h>
#endif

#include <cstdio>
#include <exception>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{
#if defined(_WIN32)
	// The arguments after the program's name, split and unquoted as Windows
	// does it.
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

	int run_audio_sample(const std::vector<std::string>& arguments)
	{
		bool smoke_test = false;
#if defined(_WIN32)
		bool com_initialized = false;
#endif
		try
		{
			smoke_test = !arguments.empty() && arguments[0] == "--smoke-test";
			if (!arguments.empty() && !(smoke_test && arguments.size() == 1))
			{
				throw std::invalid_argument("usage: AudioSample [--smoke-test]");
			}
			if (smoke_test)
			{
#if defined(_WIN32)
				if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)))
				{
					throw std::runtime_error("Could not initialize COM");
				}
				com_initialized = true;
#endif
				audio::smoke_test();
#if defined(_WIN32)
				CoUninitialize();
#endif
				return 0;
			}
			labrador::ApplicationOptions options;
			options.window_class_name = L"AudioSampleWindowClass";
			options.window_title = L"Labrador - audio sample";
			options.view_capacity = 1;
			options.max_threads = 1;
			labrador::Application app(std::move(options));
			app.initialize();
			app.load_manifest("./manifest.json");
			return app.run(std::make_unique<audio::AudioState>(&app));
		}
		catch (const std::exception& error)
		{
#if defined(_WIN32)
			if (com_initialized) { CoUninitialize(); }
#endif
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
		const std::vector<std::wstring> wide = command_arguments();
		narrow.reserve(wide.size());
		for (const std::wstring& arg : wide)
		{
			std::string s;
			s.reserve(arg.size());
			for (const wchar_t ch : arg)
			{
				s.push_back(static_cast<char>(ch));
			}
			narrow.push_back(std::move(s));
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
