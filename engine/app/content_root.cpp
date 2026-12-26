#include "engine/app/content_root.h"
#include "engine/core/diagnostic.h"
#include "engine/core/file_path.h"

#if defined(_WIN32)
#include <Windows.h>
#include <objbase.h>
#include <ShlObj.h>
#elif defined(__EMSCRIPTEN__)
#include <emscripten/em_js.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#include <cstdlib>
#elif defined(__linux__)
#include <unistd.h>
#include <cstdlib>
#endif

#include <cstdint>
#include <filesystem>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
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
#if defined(_WIN32)
			return directory.back() == '\\' || directory.back() == '/';
#else
			return directory.back() == '/';
#endif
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

	namespace
	{
		bool equals_ascii_icase(std::string_view a, std::string_view b)
		{
			if (a.size() != b.size())
			{
				return false;
			}
			for (size_t i = 0; i < a.size(); ++i)
			{
				unsigned char ca = static_cast<unsigned char>(a[i]);
				unsigned char cb = static_cast<unsigned char>(b[i]);
				if (ca >= 'a' && ca <= 'z')
				{
					ca = static_cast<unsigned char>(ca - ('a' - 'A'));
				}
				if (cb >= 'a' && cb <= 'z')
				{
					cb = static_cast<unsigned char>(cb - ('a' - 'A'));
				}
				if (ca != cb)
				{
					return false;
				}
			}
			return true;
		}

		bool is_windows_reserved_name(std::string_view app_name)
		{
			const size_t dot = app_name.find('.');
			const std::string_view stem =
				dot == std::string_view::npos ? app_name : app_name.substr(0, dot);

			if (equals_ascii_icase(stem, "CON") || equals_ascii_icase(stem, "PRN") ||
				equals_ascii_icase(stem, "AUX") || equals_ascii_icase(stem, "NUL"))
			{
				return true;
			}
			if (stem.size() == 4 &&
				stem[3] >= '1' && stem[3] <= '9' &&
				(equals_ascii_icase(stem.substr(0, 3), "COM") ||
					equals_ascii_icase(stem.substr(0, 3), "LPT")))
			{
				return true;
			}
			return false;
		}

		void validate_app_name(std::string_view app_name)
		{
			if (app_name.empty() || app_name == "." || app_name == "..")
			{
				throw std::invalid_argument(
					"user_save_directory - app_name must be a valid single folder name.");
			}
			const char last = app_name.back();
			if (last == ' ' || last == '.')
			{
				throw std::invalid_argument(
					"user_save_directory - app_name must not end with a space or dot.");
			}
			for (char character : app_name)
			{
				const unsigned char byte = static_cast<unsigned char>(character);
				if (byte < 0x20u || byte == 0x7Fu ||
					character == '/' || character == '\\' ||
					character == '<' || character == '>' ||
					character == ':' || character == '"' ||
					character == '|' || character == '?' ||
					character == '*')
				{
					throw std::invalid_argument(
						"user_save_directory - app_name contains an invalid path character.");
				}
			}
			if (is_windows_reserved_name(app_name))
			{
				throw std::invalid_argument(
					"user_save_directory - app_name must not be a reserved Windows device name.");
			}
		}

#if defined(__EMSCRIPTEN__)
		EM_JS_DEPS(labrador_content_root,
			"$getWasmTableEntry,$lengthBytesUTF8,$stringToUTF8");

		EM_JS(int, labrador_is_browser_fs, (), {
			return (typeof window !== 'undefined' && typeof FS !== 'undefined') ? 1 : 0;
		});

		using SaveSyncDoneFn = void (*)(int succeeded, const char* error);

		EM_JS(int, labrador_sync_idbfs_save, (SaveSyncDoneFn on_done), {
			const isBrowser = (typeof window !== 'undefined' &&
				typeof FS !== 'undefined');
			if (!isBrowser) {
				return 0;
			}
			const hasIdbfs = (typeof IDBFS !== 'undefined');
			const node = hasIdbfs ? FS.analyzePath('/save').object : null;
			if (!hasIdbfs || !node || !node.mount || node.mount.type !== IDBFS) {
				return -1;
			}
			const state = (globalThis.__labradorIdbfsSync ||= {
				inFlight: false,
				pending: false,
				callbacks: [],
			});
			if (on_done && !state.callbacks.includes(on_done)) {
				state.callbacks.push(on_done);
			}
			if (state.inFlight) {
				state.pending = true;
				return 1;
			}
			const notify = function (ok, message) {
				const pendingCallbacks = state.callbacks.splice(0, state.callbacks.length);
				if (pendingCallbacks.length === 0) {
					return;
				}
				const bytes = lengthBytesUTF8(message) + 1;
				const ptr = _malloc(bytes);
				if (ptr) {
					stringToUTF8(message, ptr, bytes);
				}
				try {
					for (const cb of pendingCallbacks) {
						getWasmTableEntry(cb)(ok ? 1 : 0, ptr || 0);
					}
				} finally {
					if (ptr) {
						_free(ptr);
					}
				}
			};
			const runSync = function () {
				state.inFlight = true;
				state.pending = false;
				FS.syncfs(false, function (err) {
					state.inFlight = false;
					if (err) {
						console.error("Labrador IDBFS sync failed:", err);
					}
					if (state.pending) {
						runSync();
						return;
					}
					notify(!err, err ? String(err.message ?? err) : "");
				});
			};
			runSync();
			return 1;
		});

		struct SaveSyncController
		{
			SaveSyncStatus status;
			bool warned_unavailable = false;
			std::vector<std::function<void(bool, std::string_view)>> callbacks;
		};

		SaveSyncController& save_sync_controller()
		{
			static SaveSyncController controller;
			return controller;
		}

		void on_idbfs_sync_complete(int succeeded, const char* error)
		{
			SaveSyncController& controller = save_sync_controller();
			const std::string message = error != nullptr ? std::string(error) : std::string();
			controller.status.state = succeeded != 0
				? SaveSyncState::succeeded
				: SaveSyncState::failed;
			controller.status.error = message;
			std::vector<std::function<void(bool, std::string_view)>> pending =
				std::move(controller.callbacks);
			controller.callbacks.clear();
			for (const std::function<void(bool, std::string_view)>& cb : pending)
			{
				if (cb)
				{
					cb(succeeded != 0, message);
				}
			}
		}
#else
		SaveSyncStatus& desktop_save_sync_status()
		{
			static SaveSyncStatus status;
			return status;
		}
#endif
	}

	std::string user_save_directory(std::string_view app_name)
	{
		validate_app_name(app_name);

		std::filesystem::path base;
#if defined(__EMSCRIPTEN__)
		if (labrador_is_browser_fs() != 0)
		{
			base = std::filesystem::path("/save");
		}
		else
		{
			base = std::filesystem::temp_directory_path() / "labrador-save";
		}
#elif defined(_WIN32)
		PWSTR raw = nullptr;
		const HRESULT hr = SHGetKnownFolderPath(FOLDERID_LocalAppData,
			KF_FLAG_CREATE, nullptr, &raw);
		struct CoTaskMemGuard
		{
			PWSTR ptr = nullptr;
			~CoTaskMemGuard()
			{
				if (this->ptr != nullptr)
				{
					CoTaskMemFree(this->ptr);
				}
			}
		} raw_guard{ raw };
		if (FAILED(hr) || raw == nullptr)
		{
			throw std::runtime_error(
				"user_save_directory - SHGetKnownFolderPath(FOLDERID_LocalAppData) failed.");
		}
		base = std::filesystem::path(raw);
#elif defined(__APPLE__)
		const char* home = std::getenv("HOME");
		if (home == nullptr || *home == '\0')
		{
			throw std::runtime_error(
				"user_save_directory - HOME environment variable is not set.");
		}
		base = std::filesystem::path(home) / "Library" / "Application Support";
#elif defined(__linux__)
		const char* xdg = std::getenv("XDG_DATA_HOME");
		if (xdg != nullptr && *xdg == '/')
		{
			base = std::filesystem::path(xdg);
		}
		else
		{
			const char* home = std::getenv("HOME");
			if (home == nullptr || *home == '\0')
			{
				throw std::runtime_error(
					"user_save_directory - HOME environment variable is not set.");
			}
			base = std::filesystem::path(home) / ".local" / "share";
		}
#else
#error "user_save_directory has no implementation for this platform"
#endif

		const std::filesystem::path target =
			base / path_from_utf8(std::string(app_name));
		std::error_code error;
		std::filesystem::create_directories(target, error);
		if (error)
		{
			throw std::runtime_error(
				"user_save_directory - could not create '" +
				path_to_utf8(target) + "': " + error.message());
		}

		std::string result = path_to_utf8(target);
		if (result.empty() || !ends_with_separator(result))
		{
			result += separator;
		}
		return result;
	}

	SaveSyncStatus save_sync_status()
	{
#if defined(__EMSCRIPTEN__)
		return save_sync_controller().status;
#else
		return desktop_save_sync_status();
#endif
	}

	void sync_user_save_directory()
	{
		sync_user_save_directory({});
	}

	void sync_user_save_directory(
		std::function<void(bool succeeded, std::string_view error)> on_complete)
	{
#if defined(__EMSCRIPTEN__)
		SaveSyncController& controller = save_sync_controller();
		if (on_complete)
		{
			controller.callbacks.push_back(std::move(on_complete));
		}
		controller.status.state = SaveSyncState::syncing;
		controller.status.error.clear();
		const int result = labrador_sync_idbfs_save(&on_idbfs_sync_complete);
		if (result == 1)
		{
			return;
		}
		if (result == -1)
		{
			const std::string message =
				"Browser /save is not mounted with IDBFS; saves are ephemeral. "
				"Enable LABRADOR_WEB_IDBFS_SAVES=ON or mount IDBFS at /save in pre-js.";
			if (!controller.warned_unavailable)
			{
				controller.warned_unavailable = true;
				report_diagnostic(message + "\n");
			}
			controller.status.state = SaveSyncState::unavailable;
			controller.status.error = message;
			std::vector<std::function<void(bool, std::string_view)>> pending =
				std::move(controller.callbacks);
			controller.callbacks.clear();
			for (const std::function<void(bool, std::string_view)>& cb : pending)
			{
				if (cb)
				{
					cb(false, message);
				}
			}
			return;
		}
		controller.status.state = SaveSyncState::succeeded;
		controller.status.error.clear();
		std::vector<std::function<void(bool, std::string_view)>> pending =
			std::move(controller.callbacks);
		controller.callbacks.clear();
		for (const std::function<void(bool, std::string_view)>& cb : pending)
		{
			if (cb)
			{
				cb(true, "");
			}
		}
#else
		desktop_save_sync_status().state = SaveSyncState::succeeded;
		desktop_save_sync_status().error.clear();
		if (on_complete)
		{
			on_complete(true, "");
		}
#endif
	}
}
