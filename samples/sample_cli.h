#pragma once

#if defined(_WIN32)
#include <Windows.h>
#include <shellapi.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace samples
{
	// The arguments after the program's name, split and unquoted as Windows
	// does it, so paths with spaces arrive whole.
	inline std::vector<std::wstring> command_arguments()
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
}
#endif
