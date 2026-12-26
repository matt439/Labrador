#pragma once

#include "engine/app/application.h"
#include "engine/core/state.h"

#include <cstdint>
#include <exception>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace labrador
{
	// Writes a startup or application failure message to stderr, on Windows
	// optionally shows a modal error dialog when show_dialog is true and no
	// console window is attached (also mirrors to the debugger if attached),
	// and on Emscripten forwards the message to Module.onError if supplied.
	// Never throws.
	void report_startup_error(std::string_view title, std::string_view message,
		bool show_dialog = true) noexcept;

	// Returns true if argv[1..argc-1] contains "--smoke-test".
	bool has_smoke_test_flag(int argc, const char* const* argv) noexcept;

	// Returns true if a whitespace-delimited token in command_line equals
	// L"--smoke-test". Useful for Win32 wWinMain command lines.
	bool has_smoke_test_flag(std::wstring_view command_line) noexcept;

	// Wraps `state` in a forwarding State that calls app.quit() once the
	// completed frame count reaches `frame_count`. Keeps smoke-test logic out
	// of gameplay states while forwarding all State lifecycle hooks.
	std::unique_ptr<State> wrap_smoke_test_state(Application& app,
		std::unique_ptr<State> state, std::uint64_t frame_count = 30);

	// Runs a Labrador application from options, an optional manifest path, and
	// a first-state factory while handling platform lifetime differences and
	// startup exception reporting.
	//
	// On native platforms, the Application lives on the stack and returns its
	// exit code when the loop finishes. Under Emscripten, Application::run()
	// hands the loop to the browser and unwinds the stack before the first
	// frame, so the Application is kept in static storage.
	//
	// `create_first_state` is invoked with `(Application&)` after initialize()
	// and (when `manifest_path` is non-empty) load_manifest() succeed. Any
	// std::exception or non-standard exception thrown during startup or
	// execution is passed to `on_error` (or reported through
	// report_startup_error(..., options.visible) when `on_error` is empty) and
	// returns 1.
	template <typename StateFactory>
	int run_app(ApplicationOptions options, StateFactory&& create_first_state,
		std::string_view manifest_path = {},
		std::function<void(std::string_view)> on_error = {})
	{
		const bool show_dialog = options.visible;
#if defined(__EMSCRIPTEN__)
		static std::unique_ptr<Application> app;
#endif
		try
		{
#if defined(__EMSCRIPTEN__)
			std::unique_ptr<Application> starting =
				std::make_unique<Application>(std::move(options));
			starting->initialize();
			if (!manifest_path.empty())
			{
				starting->load_manifest(std::string(manifest_path));
			}
			std::unique_ptr<State> first_state = create_first_state(*starting);
			app = std::move(starting);
			return app->run(std::move(first_state));
#else
			Application app(std::move(options));
			app.initialize();
			if (!manifest_path.empty())
			{
				app.load_manifest(std::string(manifest_path));
			}
			return app.run(create_first_state(app));
#endif
		}
		catch (const std::exception& error)
		{
#if defined(__EMSCRIPTEN__)
			app.reset();
#endif
			if (on_error)
			{
				on_error(error.what());
			}
			else
			{
				report_startup_error("Application failure", error.what(), show_dialog);
			}
			return 1;
		}
		catch (...)
		{
#if defined(__EMSCRIPTEN__)
			app.reset();
#endif
			const std::string_view unknown_message = "unknown non-standard exception";
			if (on_error)
			{
				on_error(unknown_message);
			}
			else
			{
				report_startup_error("Application failure", unknown_message, show_dialog);
			}
			return 1;
		}
	}
}
