#include "engine/app/content_root.h"
#include "engine/core/file_path.h"

#if defined(_WIN32)
#include <Windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#elif defined(__linux__)
#include <unistd.h>
#endif

#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace labrador
{
	namespace
	{
		// The platform's own separator, so that a joined path is one name on
		// every platform: a backslash means nothing to a POSIX path.
		constexpr char separator =
			static_cast<char>(std::filesystem::path::preferred_separator);

		// Whether a non-empty directory already ends in either separator,
		// which Windows accepts both of.
		bool ends_with_separator(const std::string& directory)
		{
			return directory.back() == '\\' || directory.back() == '/';
		}
	}

	std::string executable_directory()
	{
#if defined(__EMSCRIPTEN__)
		// A browser has no executable directory. The build packs a game's
		// content into the root of Emscripten's in-memory file system, so
		// the root is where the content is, which is the question this
		// function answers.
		return "/";
#elif defined(_WIN32)
		// Keep the native path wide until explicitly encoding it as UTF-8.
		// Grow the buffer until GetModuleFileNameW returns an untruncated path.
		std::vector<wchar_t> buffer(MAX_PATH);
		for (;;)
		{
			const DWORD written = GetModuleFileNameW(nullptr, buffer.data(),
				static_cast<DWORD>(buffer.size()));
			if (written == 0)
			{
				throw std::runtime_error(
					"executable_directory - GetModuleFileNameW failed.");
			}
			if (written < buffer.size())
			{
				break;
			}
			buffer.resize(buffer.size() * 2);
		}

		const std::filesystem::path executable(buffer.data());
		std::string directory = path_to_utf8(executable.parent_path());
		if (directory.empty() || !ends_with_separator(directory))
		{
			directory += separator;
		}
		return directory;
#elif defined(__APPLE__)
		std::uint32_t size = 1024u;
		std::vector<char> buffer(size);
		if (_NSGetExecutablePath(buffer.data(), &size) != 0)
		{
			buffer.resize(size);
			if (_NSGetExecutablePath(buffer.data(), &size) != 0)
			{
				throw std::runtime_error(
					"executable_directory - _NSGetExecutablePath failed.");
			}
		}

		std::filesystem::path executable(buffer.data());
		std::error_code error;
		const std::filesystem::path resolved =
			std::filesystem::weakly_canonical(executable, error);
		if (!error && !resolved.empty())
		{
			executable = resolved;
		}
		std::string directory = path_to_utf8(executable.parent_path());
		if (directory.empty() || !ends_with_separator(directory))
		{
			directory += separator;
		}
		return directory;
#elif defined(__linux__)
		std::vector<char> buffer(1024u);
		for (;;)
		{
			const ssize_t written = readlink("/proc/self/exe", buffer.data(),
				buffer.size());
			if (written < 0)
			{
				throw std::runtime_error(
					"executable_directory - readlink(/proc/self/exe) failed.");
			}
			if (static_cast<std::size_t>(written) < buffer.size())
			{
				buffer[static_cast<std::size_t>(written)] = '\0';
				break;
			}
			buffer.resize(buffer.size() * 2u);
		}

		const std::filesystem::path executable(buffer.data());
		std::string directory = path_to_utf8(executable.parent_path());
		if (directory.empty() || !ends_with_separator(directory))
		{
			directory += separator;
		}
		return directory;
#else
#error "executable_directory has no implementation for this platform"
#endif
	}

	std::string resolved_under(const std::string& directory,
		const std::string& path)
	{
		if (path_from_utf8(path).is_absolute())
		{
			return path;
		}

		std::string resolved = directory;
		if (!resolved.empty() && !ends_with_separator(resolved))
		{
			resolved += separator;
		}
		resolved += path;
		return resolved;
	}

	AssetManifest anchored_to_source(AssetManifest manifest)
	{
		if (manifest.source_path.empty())
		{
			return manifest;
		}

		// The manifest's own folder, from the path it was read at - which is
		// already resolved, so this is absolute whenever that was.
		const std::string base = path_to_utf8(
			path_from_utf8(manifest.source_path).parent_path());

		for (AssetEntry& entry : manifest.entries)
		{
			entry.directory = resolved_under(base, entry.directory);
		}
		return manifest;
	}
}
