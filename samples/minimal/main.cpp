// The smallest thing that is still a game on this engine, and the file a new
// project starts from: copy samples/minimal/, rename the target, and own
// everything inside it.
//
// Everything here is a decision the engine cannot make for you - what the
// window is called, how big it is, where your content lives, and which of your
// states runs first. Everything it does not say is the engine's, and lives in
// Application (engine/app/application.h).

#include "engine/app/application.h"
#include "engine/core/state.h"
#include "samples/minimal/states/hello_state.h"

#if defined(LABRADOR_SAMPLE_PROCESS_OBSERVATIONS)
#include "samples/minimal/native_process_report.h"
#endif

#if defined(_WIN32)
#include <Windows.h>
#endif

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <memory>
#include <string_view>
using namespace labrador;

namespace
{
#if defined(_WIN32)
	// Whether the command line asks for the smoke test, whatever spaces the
	// program that started the game put around it.
	bool asks_for_smoke_test(std::wstring_view arguments)
	{
		const std::size_t first = arguments.find_first_not_of(L" \t");
		const std::size_t last = arguments.find_last_not_of(L" \t");
		return first != std::wstring_view::npos &&
			arguments.substr(first, last - first + 1) == L"--smoke-test";
	}
#endif

	// Completed frames needed to exercise initialization, updates and drawing.
	constexpr std::uint64_t smoke_test_frames = 30;

	// --smoke-test: the game's first state, run as it is in a hidden window,
	// and the game quits on an update after reaching smoke_test_frames. It
	// is a start-up check rather than a test of what the state does - the
	// window, the device, the content and the first frames, which is what an
	// engine upgrade that moved something would break first - and ctest runs
	// it (CMakeLists.txt, MinimalSmokeTests).
	//
	// It wraps the state rather than adding a flag to it, so HelloState has no
	// test code in it and a copy wraps its own first state the same way.
	class SmokeTest : public State
	{
	public:
		SmokeTest(Application* app, std::unique_ptr<State> game) :
			app_(app), game_(std::move(game))
		{
		}

		void init() override
		{
			// The game's state reaches the stack through this one's context,
			// so anything it pushes lands on the same stack.
			this->game_->set_context(this->context());
			this->game_->init();
		}

		void update(float dt) override
		{
			this->game_->update(dt);

			// Once: the tick that quits still runs every step the clock owes.
			if (!this->quit_ &&
				this->app_->frame_timings().frame >= smoke_test_frames)
			{
				this->app_->quit();
				this->quit_ = true;
			}
		}

		void draw(Renderer& renderer) const override
		{
			this->game_->draw(renderer);
		}

		bool covers_screen() const override
		{
			return this->game_->covers_screen();
		}
		void on_suspend() override { this->game_->on_suspend(); }
		void on_resume() override { this->game_->on_resume(); }
		void on_activated() override { this->game_->on_activated(); }
		void on_deactivated() override { this->game_->on_deactivated(); }
		void on_window_size_changed(int width, int height) override
		{
			this->game_->on_window_size_changed(width, height);
		}
		bool on_close_requested() override { return this->game_->on_close_requested(); }

	private:
		Application* app_ = nullptr;
		std::unique_ptr<State> game_ = nullptr;
		bool quit_ = false;
	};
	int run_minimal(bool smoke_test)
	{
		try
		{
			ApplicationOptions options;
			options.window_class_name = L"MinimalSampleWindowClass";
			// ASCII only: this file gets copied into new projects, and a wide
			// literal's encoding depends on how the compiler was told to read the
			// source.
			options.window_title = L"Labrador - minimal sample";
			options.resolution = ScreenResolution::s_1280_720;

			// A smoke test gets the whole shell - window, device, services - with
			// nothing on screen and no focus taken.
			options.visible = !smoke_test;
			// The hidden smoke still presents each frame. Request no display
			// sync interval so this check can run on software-only CI.
			options.vsync = !smoke_test;

			// One pane, so one view's worth of recording state (also the default).
			// Every view above what a frame draws reserves extra recording storage at
			// startup that is never used. Increase this for split-screen or off-screen
			// render targets; a game that fans out says so here, and this one does not.
			options.view_capacity = 1;

#if defined(GAME_HAS_ICON_RESOURCE)
			// CMake enables this block only when GAME_ICON_FILE selects your icon.
			options.window_icon_resource = L"GAME_ICON";
#endif

			Application app(std::move(options));
#if defined(LABRADOR_SAMPLE_PROCESS_OBSERVATIONS)
			minimal_observation::ProcessReport process_report(&app, smoke_test,
				LABRADOR_OBSERVATION_SOURCE_REVISION);
#endif
			app.initialize();

			// Everything this sample draws, named in content/manifest.json. A game
			// with its own kinds of asset - levels, dialogue, whatever it has -
			// teaches them to app.resource_loader() before this line.
			//
			// Beside the executable, wherever the executable was started from:
			// a relative path here is relative to the game, not to the working
			// directory (Application::load_manifest), and the build copies the
			// content there.
			app.load_manifest("./manifest.json");

			std::unique_ptr<State> first_state = std::make_unique<HelloState>(&app);
			if (smoke_test)
			{
				first_state = std::make_unique<SmokeTest>(&app, std::move(first_state));
			}
			return app.run(std::move(first_state));
		}
		catch (const std::exception& e)
		{
			// A broken contract stops the program dead with the reason on screen,
			// never a silent abort (PHILOSOPHY T6). A smoke test has nobody to
			// close a message box, so it writes the reason and exits non-zero.
			fprintf(stderr, "startup failure: %s\n", e.what());
#if defined(_WIN32)
			if (!smoke_test)
			{
				MessageBoxA(nullptr, e.what(), "Sample - startup failure",
					MB_OK | MB_ICONERROR);
			}
#endif
			return 1;
		}
	}
}

#if defined(_WIN32)
int WINAPI wWinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE,
	_In_ LPWSTR command_line, _In_ int)
{
	return run_minimal(asks_for_smoke_test(command_line));
}
#else
int main(int argc, char** argv)
{
	const bool smoke_test =
		argc > 1 && std::string_view(argv[1]) == "--smoke-test";
	return run_minimal(smoke_test);
}
#endif
