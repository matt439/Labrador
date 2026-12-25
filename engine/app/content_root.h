#pragma once

#include "engine/assets/asset_manifest.h"

#include <functional>
#include <string>
#include <string_view>

namespace labrador
{
	// Where a game's content is, settled once, here, in the shell.
	//
	// THE WORKING DIRECTORY IS NOT AN ANSWER. A relative path handed to the C
	// runtime is resolved against wherever the process happened to be
	// started from: the build directory, which has the content beside the
	// executable because the build copies it there, or equally the
	// repository root, a shortcut, a debugger with its own idea of a start
	// directory, or a file manager, which do not. A game has to open its
	// content from all of them.
	//
	// THE POLICY IS TWO SENTENCES. A relative manifest path is relative to the
	// directory the executable was loaded from, which is where a build puts
	// the content and where an installer does too. A relative directory
	// inside the manifest is relative to the manifest, so a manifest and its
	// folders move together and the file reads the same wherever it sits.
	// An absolute path anywhere is left alone, for the game that keeps its
	// content somewhere deliberate.
	//
	// IT LIVES IN app/ AND NOT IN assets/, on purpose. The loader hands a
	// directory straight through from the file to the kind that opens it,
	// and its tests pin that it does; where the file is relative TO is a
	// question about the process, and the shell is the module that is
	// allowed to ask the machine one (application.h, default_thread_count).
	// Application::load_manifest applies both sentences; these are the
	// pieces, public so that a game with its own loading order can apply
	// them itself, and so that they are testable without a window.

	// All content path strings in this API are UTF-8.
	// The directory the running executable was loaded from, with a trailing
	// separator, so that a relative path appended to it is a path. In a
	// browser there is no such directory, and this is "/", the root of the
	// in-memory file system the build packs a game's content into.
	std::string executable_directory();

	// `path` itself if it is absolute, and otherwise `directory` + `path`.
	// `directory` is expected to end in a separator, as executable_directory
	// does; one is added if it does not.
	std::string resolved_under(const std::string& directory,
		const std::string& path);

	// The same manifest with every relative `directory` resolved under the
	// directory of the file it was read from (AssetManifest::source_path),
	// so the loader opens the folders beside the manifest rather than the
	// folders beside the process. A manifest with no source path is left as
	// it is: there is nothing to anchor to.
	AssetManifest anchored_to_source(AssetManifest manifest);

	// Returns a writable per-user save directory for `app_name` with a
	// trailing path separator, creating it if it does not yet exist. All path
	// strings are UTF-8.
	//
	// - Windows: `%LOCALAPPDATA%\<app_name>\`
	// - Linux: `$XDG_DATA_HOME/<app_name>/` or `$HOME/.local/share/<app_name>/`
	// - macOS: `$HOME/Library/Application Support/<app_name>/`
	// - WebAssembly: `/save/<app_name>/` in browser builds (temp dir under Node)
	//
	// Throws std::invalid_argument if `app_name` is empty, ".", "..", ends
	// with a space or dot, is a reserved Windows device name (CON, PRN, AUX,
	// NUL, COM1-9, LPT1-9, with or without an extension), or contains a path
	// separator, `<`, `>`, `:`, `"`, `|`, `?`, `*`, NUL, or control character.
	std::string user_save_directory(std::string_view app_name);

	enum class SaveSyncState
	{
		idle,
		syncing,
		succeeded,
		failed,
		unavailable
	};

	struct SaveSyncStatus
	{
		SaveSyncState state = SaveSyncState::idle;
		std::string error;
	};

	// Returns the current status of browser IDBFS save synchronization.
	SaveSyncStatus save_sync_status();

	// Flushes pending browser save writes when an IDBFS mount exists at /save.
	// On browser builds without an IDBFS mount, reports a one-shot diagnostic
	// and sets status to SaveSyncState::unavailable. No-op on desktop builds
	// and headless Node test runs.
	void sync_user_save_directory();

	// As above, invoking `on_complete(succeeded, error)` when synchronization
	// finishes (or synchronously on desktop / Node / unavailable mounts).
	void sync_user_save_directory(
		std::function<void(bool succeeded, std::string_view error)> on_complete);
}
