#pragma once

#include "engine/app/application.h"
#include "engine/core/state.h"

#include <cstdio>
#include <exception>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace labrador
{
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
	// std::exception thrown during startup or execution is passed to `on_error`
	// (or written to stderr when `on_error` is empty) and returns 1.
	template <typename StateFactory>
	int run_app(ApplicationOptions options, StateFactory&& create_first_state,
		std::string_view manifest_path = {},
		std::function<void(std::string_view)> on_error = {})
	{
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
				std::fprintf(stderr, "application failure: %s\n", error.what());
			}
			return 1;
		}
	}
}
