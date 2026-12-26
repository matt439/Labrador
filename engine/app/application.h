#pragma once

#include "engine/app/frame_timer.h"
#include "engine/app/window.h"
#include "engine/assets/resource_loader.h"
#include "engine/audio/audio_device.h"
#include "engine/audio/audio_resources.h"
#include "engine/core/partitioner.h"
#include "engine/core/state_context.h"
#include "engine/core/step_position.h"
#include "engine/core/thread_pool.h"
#include "engine/input/gamepads.h"
#include "engine/input/keyboard.h"
#include "engine/input/mouse.h"
#include "engine/input/touch.h"
#include "engine/render/render_resources.h"
#include "engine/render/renderer.h"
#include "engine/render/resolution_manager.h"
#include "engine/render/screen_resolution.h"
#include "engine/render/viewport_manager.h"
#include "engine/math/vector2i.h"
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace labrador
{
	class StepTimer;
	// How many logical processors the machine reports, and never fewer than one.
	//
	// It sizes the thread pool and nothing else. The renderer's view capacity
	// is a property of the layout (ApplicationOptions::view_capacity) and the
	// partition count is a property of the work (Scene::draw).
	int default_thread_count();

	// What a game hands the shell before it opens a window. Everything here is a
	// decision only the game can make - its title, the resolution it read out of
	// its own save file - which is exactly why none of it is compiled into the
	// engine (T1).
	struct ApplicationOptions
	{
		// The window class name has to be unique per process, so a game that ever
		// opens two windows needs two of these. In a browser the page owns its
		// title and there is no class, so neither is read there.
		std::wstring window_class_name = L"LabradorWindowClass";
		std::wstring window_title = L"Labrador";

		// The window's client size: one of the four presets, or, when
		// client_size is set, any size at all - 1366x768, 1600x900, a 16:10
		// shape. A set client_size is the size the window opens at, and
		// `resolution` is then only the preset label ResolutionManager reports
		// until the size matches one. Neither extent may be below the minimum
		// window size further down; validate() refuses it by name.
		ScreenResolution resolution = ScreenResolution::s_1280_720;
		std::optional<Vector2I> client_size;
		bool fullscreen = false;

		// Whether the native window is shown after its first completed frame.
		// Initialization, content loading and the first draw remain hidden;
		// failure before end_frame succeeds never reveals the window.
		// A smoke test or a capture tool says
		// false and gets the whole shell - window, device, services - with
		// nothing on screen and no focus taken, set_fullscreen included. The
		// engine never shows a window created hidden; a window shown by other
		// means is outside this contract. A browser shows whatever the page
		// shows, so it is not read there.
		bool visible = true;

		// The pointer over the window from the first frame: whether it is
		// drawn, and whether it is kept inside (Application::set_cursor_visible,
		// set_cursor_confined).
		bool cursor_visible = true;
		bool cursor_confined = false;

		// The fixed step the simulation advances at. Rendering is not capped by it.
		// Must convert to at least one StepTimer tick (at most 10,000,000 FPS).
		//
		// A MINIMISED WINDOW STILL STEPS AT THIS RATE AND DRAWS NOTHING. On
		// desktop the loop sleeps between the steps, so a wake that comes
		// late runs the steps it owes together, and no frame is drawn or
		// counted in frame_timings until the window is restored. A window
		// that is only hidden - `visible` above - is not minimised, and
		// draws.
		int target_fps = 60;

		// Whether presenting waits for the display, from the first frame.
		// Changed later through renderer()->set_vsync, which says what each
		// backend can honour. It changes presentation only: the simulation
		// still steps at target_fps.
		bool vsync = true;

		// The render thread pool's floor and ceiling. The ceiling defaults to
		// what the machine reports (APPLICATION.md#1).
		int min_threads = 1;
		int max_threads = default_thread_count();

		// The widest a frame may ever fan out, which is what sizes the
		// renderer's per-view recording state - a backend that records into
		// per-thread contexts has to make them before any frame starts. Every
		// view costs memory whether or not a frame uses it (APPLICATION.md#1).
		//
		// One view covers single-camera games by default. A split-screen game
		// sets this to its maximum simultaneous view count (for example 2 or 4).
		int view_capacity = 1;

		// Smallest the user may drag the window; below this the swap chain is not
		// worth resizing.
		int min_window_width = 320;
		int min_window_height = 200;

		// Optional fixture source, borrowed through Application destruction.
		// Null selects the configured shipping backend. A scripted source
		// must have no other reader while this application is initialized.
		ScriptedGamepadSource* scripted_gamepad_source = nullptr;

		// Explicit optional icon in the process executable. Same lookup,
		// ownership, platform and failure contract as
		// WindowOptions::window_icon_resource.
		std::optional<std::wstring> window_icon_resource = std::nullopt;

		// No explicit choice keeps the native arrow or the page's canvas style.
		std::optional<CursorShape> cursor_shape = std::nullopt;

		// Throws std::invalid_argument naming the field, rather than letting
		// a bad number reach the code that divides by it. Application calls
		// this before it opens a window. max_threads and target_fps are
		// divisors, and a game may read them from a save file it does not
		// control.
		void validate() const;
	};

	// The window Application opens for `options`, at `client_size`: every
	// WindowOptions field ApplicationOptions also has, carried across
	// unchanged. The client size is the caller's, because Application decides
	// it from `resolution` and `client_size` together.
	WindowOptions window_options_for(const ApplicationOptions& options,
		Vector2I client_size);

	// What the last completed frame cost on the CPU, as steady_clock saw it
	// (Application::frame_timings).
	//
	// DRAW AND SUBMIT TOGETHER ARE THE WORK, and how it splits between them is
	// the backend's. begin_frame_time and end_frame_time may contain waits for
	// the GPU or the display, so neither is the cost of a frame. None of this
	// is GPU time or CPU busy time, and the fields need not sum to interval.
	struct FrameTimings
	{
		// Frames completed since run() began; 0 until the first.
		std::uint64_t frame = 0;

		// The fixed steps the frame's tick ran: 0, 1, or several when the
		// clock was catching up.
		int updates = 0;

		// This tick's start minus the previous frame's. Zero on the first
		// frame and on the frame after a discontinuity - reset_elapsed_time,
		// or coming back from being hidden - because the time across one was
		// not the game's. One that arrives during a tick, as a reset after a
		// load in an update() does, zeroes that tick's frame as well, so two
		// frames in a row read zero.
		std::chrono::nanoseconds interval{};

		// The whole catch-up: the input polls, every stack update, and audio.
		std::chrono::nanoseconds update_time{};

		std::chrono::nanoseconds begin_frame_time{};

		// StateContext::draw, and any fan-out it joins.
		std::chrono::nanoseconds draw_time{};

		// submit, and the debug marker that closes the frame.
		std::chrono::nanoseconds submit_time{};

		std::chrono::nanoseconds end_frame_time{};

		// UTC observed immediately after the first successful end_frame in
		// this Application's loop, retained only when that frame is published.
		// Unknown until then; resets and suspension do not replace it. This
		// system-clock endpoint can reflect wall-clock adjustments and is not
		// a steady duration, GPU-completion time or display-latency measurement.
		std::optional<std::chrono::system_clock::time_point> first_completed_frame_utc = std::nullopt;
	};

	// The machinery every game needs and no game should write: a window, a device,
	// the services, the main loop, and the state stack. The game constructs it and
	// hands it a first state (PHILOSOPHY, Structural types) - there is no IGame to
	// implement and nothing here to subclass.
	//
	// It is used in three steps, because the game has something to say between
	// each pair:
	//
	//     Application app(options);
	//     app.initialize();                          // window, device, services
	//     app.resource_loader()->register_kind(...); // the game's own asset kinds
	//     app.load_manifest("./manifest.json");
	//     return app.run(std::make_unique<MyFirstState>(...));
	//
	// The first state is constructed last on purpose: states build drawables, and
	// a drawable resolves handles against resources that do not exist until the
	// manifest has been walked.
	class Application : public DeviceNotify, public StateContext,
		public WindowNotify
	{
	public:
		explicit Application(ApplicationOptions options);
		~Application() override;

		Application(const Application&) = delete;
		Application& operator=(const Application&) = delete;

		// Creates the window, device and services. A native window stays hidden
		// until run() completes its first frame; visible=false keeps it hidden.
		// Throws std::runtime_error naming the step that failed (T6).
		// Native construction throws std::invalid_argument for a NUL title
		// or an empty/NUL explicit icon name, before registering the window.
		void initialize();

		// Loads everything the manifest names. Register any game-specific kinds
		// before calling this, or the walk throws naming the kind it does not know.
		//
		// A RELATIVE PATH IS RELATIVE TO THE EXECUTABLE, not to the working
		// directory, and a relative directory inside the manifest is relative
		// to the manifest (engine/app/content_root.h says why).
		// "./manifest.json" therefore means the file beside the game,
		// wherever the game was started from. An absolute path is
		// taken as it is.
		//
		// Multiple manifests may be loaded: each successful call accumulates
		// its entries for device-loss restoration, replacing only matching
		// (kind, name) entries in place. Failed manifests are not kept.
		//
		// Throws std::logic_error naming this call if initialize() has not
		// run, because there is no loader to load into (T6).
		void load_manifest(const std::string& manifest_path);

		// Takes the first state and runs until the window closes. Returns the
		// process exit code.
		//
		// IN A BROWSER IT DOES NOT RETURN, AND THE APPLICATION MUST NOT BE A
		// LOCAL IN main. The frame loop is the browser's, so this hands it the
		// first frame and gives control back to the page by unwinding the
		// stack, main's included and destructors and all, before that frame
		// runs (Window::pump_until_quit). An Application declared in main is
		// destroyed there, and its window says so on the way out; one that
		// outlives main - a static - is the shape a web entry point has.
		// Nothing after this call in main ever runs, and quit() ends the loop
		// rather than returning here.
		//
		// Throws std::logic_error naming this call if initialize() has not
		// run, on either platform and before the first state is entered, so
		// no init() meets a service that does not exist (T6).
		int run(std::unique_ptr<State> first_state);

		// Closes the window, which ends run(), without asking on_close_requested().
		// Native user close requests first ask the top state; a game asking to
		// exit here has already made its decision. This is the final quit path:
		// a game asking to exit does not need to know which platform it is on.
		// In a browser the page is told, and decides what comes next; the
		// states and services are released on a later task (APPLICATION.md#7).
		// If called during update, the tick completes its remaining fixed steps
		// but does not draw or publish another completed frame. Before
		// initialize() there is no window, and it does nothing.
		void quit();

		// THE LAYOUT SIZE FOLLOWS THE WINDOW. However the window comes to change
		// size - any call below, or a user dragging an edge, which no game
		// asked for at all - ResolutionManager is re-pointed at the new CLIENT
		// size before the renderer resizes its back buffer. All of them arrive as
		// the window's size report - WM_SIZE on Windows - so
		// on_window_size_changed is the single place that holds the invariant,
		// and it cannot be got at from a game (APPLICATION.md#2).
		//
		// Called before initialize(), each of the three below only records
		// what was asked, as the cursor calls further down do, and the window
		// initialize() opens is the one it would have been.

		// Resizes the window so the game gets `resolution` pixels of CLIENT area,
		// and re-points the resolution manager at what it actually got. The game
		// decides which resolution and when - it is reading its own options menu
		// - and the engine owns what that means to a window, frame included.
		void set_resolution(ScreenResolution resolution);

		// The same for a size no preset names, in CLIENT pixels. A size past
		// the monitor's comes back clamped, and the layout follows what the
		// window got. resolution_manager()->resolution() keeps the preset
		// last asked for unless this size is one of the four. Throws
		// std::invalid_argument, changing nothing, when either extent is
		// below ApplicationOptions::min_window_width or min_window_height.
		void set_resolution(const Vector2I& client_size);

		// Switches between a borderless full-screen window and an ordinary one.
		// Going full screen adopts the monitor's size; coming back adopts the
		// resolution last requested, not the monitor size just vacated.
		void set_fullscreen(bool fullscreen);

		// Whether the window is full screen: what set_fullscreen last asked,
		// until the platform says otherwise. A browser or SDL3 desktop window
		// may change it externally (Escape, compositor, or refusal), and this
		// follows what it decided, so an options menu reading it shows truth.
		bool fullscreen() const;

		// Updates the native caption through Window::set_title, on the application
		// thread. Before initialize(), keeps the title for the window's startup.
		// Native startup validates that deferred text when it creates the window.
		// The requested option changes only after a live window accepts the call.
		// Browser pages keep their own title; calling this does not change it.
		void set_window_title(const std::wstring& title);

		// Whether the pointer is drawn over the window. A game played with a
		// pad hides it; the mouse is still read, so a hidden pointer still
		// moves and clicks. Over anything but the client area the pointer is
		// the platform's (Window::set_cursor_visible).
		void set_cursor_visible(bool visible);
		bool cursor_visible() const;

		// The requested client-area shape, independent of visibility and
		// confinement (Window::set_cursor_shape). std::nullopt selects the native arrow
		// or prior canvas style. Kept before initialize() as an initial option;
		// invalid enumerators throw std::invalid_argument without changing it.
		void set_cursor_shape(std::optional<CursorShape> shape);
		std::optional<CursorShape> cursor_shape() const;

		// Whether the pointer is kept inside the window while the window is
		// active - on desktop; a browser cannot confine a pointer, and this
		// does nothing there (Window::set_cursor_confined). The answer below
		// is what was asked, on either platform.
		void set_cursor_confined(bool confined);
		bool cursor_confined() const;

		// Tells the clock that the time just spent was not gameplay.
		//
		// The step is fixed, so a long blocking call - loading a level, reading
		// a save - is not one enormous dt. It is a backlog, and the next tick
		// pays it off by running update() as many times as it takes, at full
		// speed, on a world that has not been drawn yet. A client that swallows
		// the first frame after a load instead pays for one frame and fixes
		// nothing beyond it.
		void reset_elapsed_time();

		// The CPU times of the last frame this loop completed (FrameTimings),
		// which a game cannot take itself: begin_frame, submit, end_frame and
		// the catch-up count all run inside the loop.
		//
		// WRITTEN BETWEEN FRAMES, after a frame's end_frame returns, so an
		// update or a draw reads the last frame completed before it. A copy,
		// safe to read from a draw worker.
		//
		// ONLY THE LOOP'S OWN FRAMES. A tick that renders nothing - before the
		// first update, or while the window is minimised - publishes
		// nothing, and neither does a frame that throws. A frame a game
		// draws itself, such as a capture (Renderer::read_back_buffer), is
		// not one of them, and the time it takes inside an update is part of
		// update_time.
		//
		// THE CLOCK'S RESOLUTION IS THE PLATFORM'S. In a browser steady_clock
		// is performance.now(), which a page without cross-origin isolation
		// may coarsen to about 100 microseconds, so a short phase there can
		// read as zero. Which phase holds the waits is the backend's
		// (SEAM.md#6).
		FrameTimings frame_timings() const;

		// How far between two fixed steps the frame being drawn falls
		// (StepPosition), for a draw that wants motion smoother than the step.
		//
		// WRITTEN TWICE A TICK. Before each update() it is that update's own
		// step with a fraction of 0, so an update - and a frame drawn inside
		// one, such as a capture - sees the step being run. After the tick's
		// last update and before its draw it is the last step run and how far
		// past it the frame falls. A reference to one member that stays put,
		// so a drawable may hold a pointer to it for the Application's life,
		// and safe to read from a draw worker.
		//
		// A STATE THAT WAS NOT UPDATED MUST NOT USE THE FRACTION. Only the top
		// of the stack is updated, and a match drawn under a pause menu has
		// stopped while the fraction goes on cycling: extrapolated, it shimmers
		// back and forth by up to a step's motion. That is what `step` is for -
		// a drawable that records it in update() and finds it unchanged in
		// draw() was updated on the latest step, and one that finds it moved
		// on was not, and draws where it is.
		//
		// On a display at the step's own rate the fraction barely moves from
		// frame to frame, and nothing drawn with it looks different.
		const StepPosition& step_position() const;

		// The services. Every one of these is null until initialize() has run -
		// which is what ApplicationOptions is for: anything the game needs to say
		// before there is a window to say it to belongs in the options, not in a
		// call against a service that does not exist yet.
		//
		// After that they are created once and never reseated, so an object may
		// hold one for its whole life - device loss recreates GPU objects in place
		// and leaves service identity alone (PHILOSOPHY, Services and lifetimes).
		// In a browser, which never destroys the Application, the task after the
		// window closes - by quit, or by an exception the window caught - clears
		// the states and destroys every service, and each accessor here answers
		// null from then on (APPLICATION.md#7). Nothing holds a service past the
		// page's onQuit or onError.
		//
		// Borrowed, every one: the Application owns them and outlives the states
		// it runs.
		//
		// ~Application drains the state stack before any service is destroyed,
		// so a state may release a service in its destructor, which is the
		// teardown pattern state_context.h documents (APPLICATION.md#3).
		Renderer* renderer() const;
		RenderResources* render_resources() const;
		AudioDevice* audio_device() const;
		AudioResources* audio_resources() const;
		ResourceLoader* resource_loader() const;
		ResolutionManager* resolution_manager() const;
		ViewportManager* viewport_manager() const;
		ThreadPool* thread_pool() const;
		const Partitioner* partitioner() const;
		Gamepads* gamepads() const;

		// The other three devices. All are polled beside the pads, once per
		// fixed update before that update's states run, so every edge in the
		// engine is measured across the same poll boundary whichever device
		// it came from. A rendered frame that runs no update polls nothing,
		// and one that catches up polls once per update it runs.
		//
		// They differ from Gamepads only in where their data comes from: these
		// are fed from the window's messages (engine/input/keyboard.h).
		//
		// Touch is live while the player is here - the window in the
		// foreground and shown - whether or not the canvas has the keyboard,
		// because a finger reaches the canvas only by touching it, and a phone
		// may never give a canvas the keyboard at all.
		Keyboard* keyboard() const;
		Mouse* mouse() const;
		Touch* touch() const;

		// The native window, as Renderer::create_device takes it
		// (Window::handle): an HWND under Win32, an SDL_Window* under
		// LABRADOR_WINDOW_BACKEND=sdl3, or the canvas selector in a browser.
		// Null before initialize(), like the services.
		void* window() const;

		// The current native window's nominal display metadata, queried on
		// the application/window thread (Window::display_info). Before
		// initialize() and after closure it is unknown; browser builds
		// populate content_scale from devicePixelRatio while leaving
		// monitor_id and nominal_refresh_hz unknown.
		WindowDisplayInfo display_info() const;

	private:
		// DECLARATION ORDER IS LOAD-BEARING BELOW THIS LINE.
		//
		// The COM apartment initialize() opens on Windows, closed when this
		// member is destroyed. Declared before everything, so it is destroyed
		// after every service that was made or used under it, the audio
		// device and the renderer included (APPLICATION.md#4). Elsewhere it
		// holds nothing.
		struct ComApartment
		{
			ComApartment() = default;
			~ComApartment();

			ComApartment(const ComApartment&) = delete;
			ComApartment& operator=(const ComApartment&) = delete;

			bool initialized = false;
		};
		ComApartment com_apartment_;

		// Members destruct in reverse declaration order, and the audio device
		// owns every wave bank and every voice opened against it, so it is
		// the FIRST SERVICE declared and the LAST to die - after the
		// AudioResources whose banks hold a borrowed pointer to it
		// (APPLICATION.md#4).
		std::unique_ptr<AudioDevice> audio_device_ = nullptr;

		ApplicationOptions options_;
		std::unique_ptr<Window> window_ = nullptr;

		// AND THE TABLE IS DECLARED BEFORE THE RENDERER, so it dies after one:
		// render_resources.h states it as a term of the seam
		// (APPLICATION.md#4).
		std::unique_ptr<RenderResources> render_resources_ = nullptr;
		std::unique_ptr<Renderer> renderer_ = nullptr;
		std::unique_ptr<StepTimer> timer_ = nullptr;
		FrameTimer frame_timer_ = FrameTimer();
		FrameTimings frame_timings_ = FrameTimings();
		StepPosition step_position_ = StepPosition();

		std::unique_ptr<AudioResources> audio_resources_ = nullptr;
		std::unique_ptr<ResourceLoader> resource_loader_ = nullptr;
		std::unique_ptr<ResolutionManager> resolution_manager_ = nullptr;
		std::unique_ptr<ViewportManager> viewport_manager_ = nullptr;
		std::unique_ptr<ThreadPool> thread_pool_ = nullptr;
		std::unique_ptr<Partitioner> partitioner_ = nullptr;
		// Reader first, so it outlives the Gamepads that borrows it.
		std::unique_ptr<GamepadReader> gamepad_reader_ = nullptr;
		std::unique_ptr<Gamepads> gamepads_ = nullptr;

		// No reader above either of these, because neither has one to borrow.
		// They are fed from the window instead, which is why they are created
		// alongside the pads and not beside a backend.
		std::unique_ptr<Keyboard> keyboard_ = nullptr;
		std::unique_ptr<Mouse> mouse_ = nullptr;
		std::unique_ptr<Touch> touch_ = nullptr;

		bool content_loaded_ = false;
		bool running_ = false;

		void update();

		// Runs every fixed step the clock owes and publishes the step
		// position a draw after them would read. Answers how many ran.
		int run_owed_updates();

		// Points the resolution manager at the size the game last asked for:
		// the preset, then client_size over it when one is set, so the label
		// stays the preset unless the size is one.
		void point_at_requested_size();

		// Fills in the marks after the update, and publishes them once the
		// frame has ended.
		void render(FrameMarks& marks);

		// WindowNotify. The window forwards these; nothing else calls them,
		// and they are private because a private override is still reachable
		// through the base pointer the window holds. APPLICATION.md#5 says
		// why they stay on Application rather than moving into Window.
		void tick() override;

		// The steps tick() runs and no frame: what a minimised window gets.
		// Answers the time until the clock owes the next step, which is how
		// long the window's loop may sleep (engine/app/frame_timer.h).
		std::chrono::nanoseconds tick_minimized() override;

		// The four that mean "the player is looking at us" or "the player is
		// not". Non-const because they reach the state stack: see WindowNotify.
		void on_activated() override;
		void on_deactivated() override;
		void on_suspending() override;
		void on_resuming() override;

		// Only the keyboard and the mouse, which is all a canvas losing the
		// keyboard means: the pads and the stack are left alone.
		void on_keyboard_gained() override;
		void on_keyboard_lost() override;
		void on_fullscreen_changed(bool fullscreen) override;

		// A browser's quit: the states, then every service but the closed
		// window, in the order the destructor would release them
		// (APPLICATION.md#7).
		void on_closed() override;
		bool on_close_requested() override;
		void on_window_moved() const override;
		void on_window_size_changed(int width, int height) override;

		// Straight into the devices, every one of them. Nothing is interpreted
		// on the way past: what a key means is the game's, and what a key IS
		// was decided by the window.
		void on_key_down(Key key) const override;
		void on_key_up(Key key) const override;
		void on_text(char32_t codepoint) const override;
		void on_key_label(Key key, std::string_view label) const override;
		void on_key_labels_invalidated() const override;
		void on_mouse_move(int x, int y) const override;
		void on_mouse_button_down(MouseButton button) const override;
		void on_mouse_button_up(MouseButton button) const override;
		void on_mouse_capture_lost() const override;
		void on_mouse_wheel(float notches) const override;
		void on_mouse_wheel_horizontal(float notches) const override;
		void on_touch_down(uint32_t point, int x, int y) const override;
		void on_touch_move(uint32_t point, int x, int y) const override;
		void on_touch_up(uint32_t point, int x, int y) const override;
		void on_touch_cancel(uint32_t point) const override;

		// The keyboard and the mouse at once, because every reason to tell one
		// is a reason to tell the other: losing the foreground and being
		// suspended both mean the key-ups and button-ups for whatever is held
		// will be delivered somewhere else. Touch is told beside it, by
		// settle_presence, because losing the keyboard is not a reason to
		// lose the fingers.
		void set_input_focus(bool focused) const;

		// WHAT THE WINDOW HAS SAID, AS THREE FACTS, because the platforms
		// do not agree on which of them arrive together. Foreground is
		// on_activated, shown is on_resuming, and has_keyboard_ is
		// on_keyboard_gained, which only a canvas separates from the first.
		// The player is here when the window is in the foreground and shown;
		// the keyboard and the mouse need that and the keyboard as well
		// (APPLICATION.md#6).
		bool foreground_ = true;
		bool shown_ = true;
		bool has_keyboard_ = true;
		bool initialized_ = false;
		bool initialize_attempted_ = false;

		// Brings the pads, the fed devices and the stack into line with the
		// three facts above. Touch follows the first two alone, as the pads
		// do.
		void settle_presence();

		void create_window();
		void create_services();

		// DeviceNotify
		void on_device_lost() override;
		void on_device_restored() override;
	};
}
