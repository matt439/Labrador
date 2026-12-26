#include "engine/app/application.h"
#include "engine/app/content_root.h"
#include "engine/assets/asset_manifest_loader.h"
#include "engine/core/step_timer.h"
#include "engine/render/resource_factory.h"
#include "engine/math/vector2f.h"

#if defined(_WIN32)
#include <objbase.h>
#endif

#include <chrono>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <utility>

namespace labrador
{
	int default_thread_count()
	{
		const unsigned int reported = std::thread::hardware_concurrency();
		// Zero means the implementation could not tell. One is the honest
		// answer to "I do not know" - guessing high is the mistake this
		// function exists to stop making.
		return reported == 0u ? 1 : static_cast<int>(reported);
	}

	void ApplicationOptions::validate() const
	{
		Window::validate_cursor_shape(this->cursor_shape);
		const auto require = [](bool condition, const char* message)
			{
				if (!condition)
				{
					throw std::invalid_argument(message);
				}
			};

		require(this->target_fps > 0,
			"ApplicationOptions::target_fps must be greater than zero.");
		require(StepTimer::SecondsToTicks(1.0 / this->target_fps) > 0,
			"ApplicationOptions::target_fps exceeds the timer resolution.");
		require(this->min_threads >= 1,
			"ApplicationOptions::min_threads must be at least 1.");
		require(this->max_threads >= this->min_threads,
			"ApplicationOptions::max_threads must be at least min_threads.");
		require(this->view_capacity >= 1,
			"ApplicationOptions::view_capacity must be at least 1.");
		require(this->min_window_width > 0,
			"ApplicationOptions::min_window_width must be greater than zero.");
		require(this->min_window_height > 0,
			"ApplicationOptions::min_window_height must be greater than zero.");
		if (this->client_size.has_value())
		{
			require(this->client_size->x >= this->min_window_width,
				"ApplicationOptions::client_size is narrower than min_window_width.");
			require(this->client_size->y >= this->min_window_height,
				"ApplicationOptions::client_size is shorter than min_window_height.");
		}
		require(!this->window_class_name.empty(),
			"ApplicationOptions::window_class_name must not be empty.");
		require(this->window_class_name.find(L'\0') == std::wstring::npos,
			"ApplicationOptions::window_class_name must not contain embedded NUL.");
		ResolutionManager preset_manager;
		preset_manager.set_resolution(this->resolution);
		const Vector2I preset_size = preset_manager.resolution_ivec();
		if (!this->client_size.has_value())
		{
			require(preset_size.x >= this->min_window_width,
				"ApplicationOptions::resolution is narrower than min_window_width.");
			require(preset_size.y >= this->min_window_height,
				"ApplicationOptions::resolution is shorter than min_window_height.");
		}
	}

	WindowOptions window_options_for(const ApplicationOptions& options,
		Vector2I client_size)
	{
		WindowOptions window_options;
		window_options.window_class_name = options.window_class_name;
		window_options.window_title = options.window_title;
		window_options.client_size = client_size;
		window_options.fullscreen = options.fullscreen;
		window_options.visible = options.visible;
		window_options.cursor_visible = options.cursor_visible;
		window_options.cursor_confined = options.cursor_confined;
		window_options.min_window_width = options.min_window_width;
		window_options.min_window_height = options.min_window_height;
		window_options.window_icon_resource = options.window_icon_resource;

		window_options.cursor_shape = options.cursor_shape;
		return window_options;
	}

	Application::Application(ApplicationOptions options) :
		options_(std::move(options)),
		timer_(std::make_unique<StepTimer>())
	{
		// Before anything is built out of them, and before the window exists,
		// so a bad number is a message rather than a first-frame crash.
		this->options_.validate();
	}

	Application::~Application()
	{
		// FIRST, BEFORE ANYTHING BELOW IS TOUCHED AND BEFORE ANY MEMBER IS
		// DESTROYED. The live states are frames_ in the StateContext base, and
		// [class.dtor]/8 destroys members before bases - so without this line
		// every service declared in the header has already gone by the time
		// ~StateContext destroys the states that point at them, on every exit
		// path, since run() returns the instant WM_QUIT arrives with the stack
		// still full. Reordering the base list cannot fix it. See
		// StateContext::clear.
		this->clear();

		if (this->audio_device_)
		{
			this->audio_device_->suspend();
		}

		// The COM apartment closes after this body, when com_apartment_ is
		// destroyed: last of all, behind every service (application.h).
	}

	Application::ComApartment::~ComApartment()
	{
#if defined(_WIN32)
		if (this->initialized)
		{
			CoUninitialize();
		}
#endif
	}

	void Application::initialize()
	{
		if (this->initialized_ || this->initialize_attempted_)
		{
			throw std::logic_error(
				"Application::initialize() may only be called once.");
		}
		this->initialize_attempted_ = true;
		// Initialize the COM apartment on Windows for callers and platform
		// libraries that expect one; a browser build has no counterpart. If
		// the calling thread already joined an apartment (e.g., STA via SDL3
		// or shell dialogs), tolerate RPC_E_CHANGED_MODE without taking
		// ownership of it (do not call CoUninitialize on destruction).
#if defined(_WIN32)
		if (!this->com_apartment_.initialized)
		{
			const HRESULT hr = CoInitializeEx(nullptr, COINITBASE_MULTITHREADED);
			if (hr == RPC_E_CHANGED_MODE)
			{
				this->com_apartment_.initialized = false;
			}
			else if (FAILED(hr))
			{
				throw std::runtime_error("CoInitializeEx failed.");
			}
			else
			{
				this->com_apartment_.initialized = true;
			}
		}
#endif

		this->resolution_manager_ = std::make_unique<ResolutionManager>();
		this->point_at_requested_size();

		this->renderer_ = std::make_unique<Renderer>();
		this->renderer_->set_device_notify(this);

		this->create_window();

		// Which audio API this opens, and whether it opens one at all, is
		// engine/audio/<backend>/'s business and is chosen in CMake, debug flags
		// included.
		this->audio_device_ = std::make_unique<AudioDevice>();

		const Vector2I size =
			this->resolution_manager_->resolution_ivec();

		// The layout's number, not the pool's. A thread count here builds the
		// backend's per-view recording state once per thread the machine might
		// ever run, to draw a frame whose pane count the game states in
		// ApplicationOptions::view_capacity.
		this->renderer_->set_vsync(this->options_.vsync);
		this->renderer_->create_device(this->window_->handle(), size.x, size.y,
			this->options_.view_capacity);

		this->create_services();

		this->gamepad_reader_ = this->options_.scripted_gamepad_source ?
			std::make_unique<GamepadReader>(*this->options_.scripted_gamepad_source) :
			std::make_unique<GamepadReader>();
		this->gamepads_ = std::make_unique<Gamepads>(this->gamepad_reader_.get());

		// No reader to give either of these: the window feeds them. They exist
		// from here on so that a message arriving before the first frame has
		// somewhere to land - WM_MOUSEMOVE turns up the moment the cursor is
		// over a window that has only just been shown.
		this->keyboard_ = std::make_unique<Keyboard>();
		this->mouse_ = std::make_unique<Mouse>();
		this->touch_ = std::make_unique<Touch>();
		this->window_->refresh_key_labels();

		// Apply any focus report made before the input services existed. Native
		// activation arrives on the first-frame reveal; a canvas may already
		// have reported that the page's keyboard belongs to another element.
		this->set_input_focus(this->foreground_ && this->shown_ &&
			this->has_keyboard_);
		this->touch_->set_focused(this->foreground_ && this->shown_);
		if (!this->shown_)
		{
			this->audio_device_->suspend();
		}
		if (!(this->foreground_ && this->shown_))
		{
			this->gamepad_reader_->suspend();
		}

		this->timer_->SetFixedTimeStep(true);
		this->timer_->SetTargetElapsedSeconds(
			1.0 / static_cast<double>(this->options_.target_fps));
		this->initialized_ = true;
	}

	void Application::create_window()
	{
		const WindowOptions window_options = window_options_for(this->options_,
			this->resolution_manager_->resolution_ivec());

		// Size reports must reach the layout before create_device reads it.
		// Application alone owns deferred reveal, through Window's private
		// constructor; no game-side platform show call is required.
		this->window_.reset(new Window(window_options, this, true));
	}

	void Application::create_services()
	{
		this->thread_pool_ = std::make_unique<ThreadPool>(
			this->options_.min_threads, this->options_.max_threads);

		this->render_resources_ = std::make_unique<RenderResources>();
		this->audio_resources_ = std::make_unique<AudioResources>();

		// The draw lists resolve handles against the table, so the renderer has
		// to be told where it is. It could not be told at create_device time:
		// the loader needs a device before it can put anything in a table.
		this->renderer_->set_resources(this->render_resources_.get());
		add_white_texture(*this->renderer_, *this->render_resources_);
		restore_render_targets(*this->renderer_, *this->render_resources_);

		this->resource_loader_ = std::make_unique<ResourceLoader>(
			this->render_resources_.get(), this->renderer_.get(),
			this->audio_resources_.get(), this->audio_device_.get());

		this->viewport_manager_ = std::make_unique<ViewportManager>(
			this->resolution_manager_.get());

		this->partitioner_ = std::make_unique<Partitioner>();
	}

	void Application::load_manifest(const std::string& manifest_path)
	{
		// There is no loader to walk the manifest into until initialize() has
		// built one, and saying so is the difference between a message and an
		// access violation (T6).
		if (!this->resource_loader_)
		{
			throw std::logic_error("Application::load_manifest was called "
				"before Application::initialize().");
		}

		// Both sentences of content_root.h: the manifest under the
		// executable's directory unless it is absolute, and every relative
		// directory inside it under the manifest's.
		const std::string path =
			resolved_under(executable_directory(), manifest_path);
		this->resource_loader_->load_manifest(
			anchored_to_source(read_asset_manifest(path.c_str())));
		this->content_loaded_ = true;
	}

	int Application::run(std::unique_ptr<State> first_state)
	{
		// Before the first state is entered, not after: its init() is the
		// game's own code, and would be the first to meet a null service.
		if (!this->initialized_ || !this->window_)
		{
			throw std::logic_error("Application::run was called before "
				"Application::initialize().");
		}
		if (this->running_)
		{
			throw std::logic_error("Application::run is already active.");
		}
		if (this->window_->handle() == nullptr)
		{
			throw std::logic_error(
				"Application::run was called on a closed window.");
		}

		struct RunningGuard
		{
			bool& active;
			explicit RunningGuard(bool& flag) : active(flag) { this->active = true; }
			~RunningGuard() { this->active = false; }
		};
		RunningGuard guard(this->running_);

		// Start the simulation clock when the loop begins rather than
		// billing initialize() and manifest-loading time as owed updates.
		// Keep it before first_state->init() so a state's own init() cost
		// is still seen by the first tick.
		this->timer_->ResetElapsedTime();
		this->transition_to(std::move(first_state));

		this->window_->pump_until_quit();
		return this->window_->exit_code();
	}

	// Before initialize() there is no window to close, and nothing is
	// running for a quit to end.
	void Application::quit()
	{
		if (this->window_)
		{
			this->window_->close();
		}
	}

	// The three below keep what was asked in the options, as set_cursor_*
	// do, so a call before the window exists is the option it would have
	// been: initialize() sizes the window from them.
	void Application::set_resolution(ScreenResolution resolution)
	{
		ApplicationOptions requested = this->options_;
		requested.resolution = resolution;
		requested.client_size.reset();
		requested.validate();
		if (this->window_ && this->window_->handle() == nullptr)
		{
			return;
		}
		if (!this->window_ || !this->resolution_manager_)
		{
			this->options_ = requested;
			return;
		}
		ResolutionManager target_manager;
		target_manager.set_resolution(resolution);
		const Vector2I target_size = target_manager.resolution_ivec();
		const ApplicationOptions previous_options = this->options_;
		const ScreenResolution previous_resolution =
			this->resolution_manager_->resolution();
		const Vector2I previous_size =
			this->resolution_manager_->resolution_ivec();
		try
		{
			this->options_ = requested;
			this->resolution_manager_->set_resolution(resolution);
			// The WM_SIZE this produces re-points the resolution manager at what
			// the window actually became, which is not always what was asked for -
			// a size past the monitor's comes back clamped.
			this->window_->resize_client(target_size);
		}
		catch (...)
		{
			this->options_ = previous_options;
			this->resolution_manager_->set_resolution(previous_resolution);
			this->resolution_manager_->set_resolution_exactly(previous_size);
			throw;
		}
	}

	void Application::set_resolution(const Vector2I& client_size)
	{
		// Checked against a copy, so a refused size leaves the options as
		// they were and the message names the same fields validate() does.
		ApplicationOptions requested = this->options_;
		requested.client_size = client_size;
		requested.validate();

		if (this->window_ && this->window_->handle() == nullptr)
		{
			return;
		}
		if (!this->window_ || !this->resolution_manager_)
		{
			this->options_.client_size = client_size;
			return;
		}
		const ApplicationOptions previous_options = this->options_;
		const ScreenResolution previous_resolution =
			this->resolution_manager_->resolution();
		const Vector2I previous_size =
			this->resolution_manager_->resolution_ivec();
		try
		{
			this->options_.client_size = client_size;
			this->resolution_manager_->set_resolution_exactly(client_size);
			this->window_->resize_client(client_size);
		}
		catch (...)
		{
			this->options_ = previous_options;
			this->resolution_manager_->set_resolution(previous_resolution);
			this->resolution_manager_->set_resolution_exactly(previous_size);
			throw;
		}
	}

	void Application::set_fullscreen(bool fullscreen)
	{
		if (this->window_ && this->window_->handle() == nullptr)
		{
			return;
		}
		if (!this->window_ || !this->resolution_manager_)
		{
			this->options_.fullscreen = fullscreen;
			return;
		}

		const bool previous_fullscreen = this->options_.fullscreen;
		const ScreenResolution previous_resolution =
			this->resolution_manager_->resolution();
		const Vector2I previous_size =
			this->resolution_manager_->resolution_ivec();
		try
		{
			this->options_.fullscreen = fullscreen;
			if (fullscreen)
			{
				this->window_->enter_fullscreen();
			}
			else
			{
				// BACK TO THE SIZE THE GAME ASKED FOR, WHICH IS NOT THE SIZE THE
				// MANAGER HOLDS. resolution_ivec() is the live window rather than the
				// requested preset, so while full screen
				// it is the monitor - reading it here would keep the window at
				// monitor size with a caption on it. options_.resolution is the last
				// thing a game actually requested, with client_size over it when
				// one is set, so the manager is re-pointed at it, and the WM_SIZE
				// below then corrects it to whatever client area that yields.
				this->point_at_requested_size();
				this->window_->leave_fullscreen(
					this->resolution_manager_->resolution_ivec());
			}
		}
		catch (...)
		{
			this->options_.fullscreen = previous_fullscreen;
			this->resolution_manager_->set_resolution(previous_resolution);
			this->resolution_manager_->set_resolution_exactly(previous_size);
			throw;
		}
	}

	void Application::point_at_requested_size()
	{
		this->resolution_manager_->set_resolution(this->options_.resolution);
		if (this->options_.client_size.has_value())
		{
			this->resolution_manager_->set_resolution_exactly(
				*this->options_.client_size);
		}
	}

	bool Application::fullscreen() const
	{
		return this->options_.fullscreen;
	}

	void Application::set_window_title(const std::wstring& title)
	{
		std::wstring requested = title;
		if (this->window_)
		{
			if (this->window_->handle() == nullptr)
			{
				return;
			}
			this->window_->set_title(requested);
		}
		this->options_.window_title = std::move(requested);
	}

	// Kept in the options as well as handed on, so a call before the window
	// exists is the option it would have been.
	void Application::set_cursor_visible(bool visible)
	{
		if (this->window_)
		{
			if (this->window_->handle() == nullptr)
			{
				return;
			}
			this->window_->set_cursor_visible(visible);
		}
		this->options_.cursor_visible = visible;
	}

	bool Application::cursor_visible() const
	{
		return this->options_.cursor_visible;
	}

	void Application::set_cursor_shape(std::optional<CursorShape> shape)
	{
		Window::validate_cursor_shape(shape);
		if (this->window_)
		{
			if (this->window_->handle() == nullptr)
			{
				return;
			}
			this->window_->set_cursor_shape(shape);
		}
		this->options_.cursor_shape = shape;
	}

	std::optional<CursorShape> Application::cursor_shape() const
	{
		return this->options_.cursor_shape;
	}

	void Application::set_cursor_confined(bool confined)
	{
		if (this->window_)
		{
			if (this->window_->handle() == nullptr)
			{
				return;
			}
			this->window_->set_cursor_confined(confined);
		}
		this->options_.cursor_confined = confined;
	}

	bool Application::cursor_confined() const
	{
		return this->options_.cursor_confined;
	}

	void Application::reset_elapsed_time()
	{
		this->timer_->ResetElapsedTime();
		this->frame_timer_.discontinuity();
	}

	FrameTimings Application::frame_timings() const
	{
		return this->frame_timings_;
	}

	const StepPosition& Application::step_position() const
	{
		return this->step_position_;
	}

	// SIX STEADY CLOCK READS A RENDERED TICK: one at each
	// phase boundary and none per view or per object
	// (T8). In a browser each is a call out to performance.now(), so the
	// number is fixed here rather than grown by whoever adds a phase. The
	// first completed frame also takes one UTC endpoint before publication.
	void Application::tick()
	{
		this->frame_timer_.begin(std::chrono::steady_clock::now());

		const int updates = this->run_owed_updates();

		// A state can close the window during a fixed update. Every owed
		// update still runs, but a closed window has no frame to present.
		if (this->window_->handle() == nullptr)
		{
			return;
		}

		FrameMarks marks;
		marks.updates = updates;
		marks.updated = std::chrono::steady_clock::now();
		this->render(marks);
	}

	// A MINIMISED WINDOW IS STEPPED AND NOT DRAWN. state.h publishes that a
	// state not told of the background goes on being updated, so the steps
	// keep their rate; a frame nobody can see is the only thing given up,
	// and with it every backend's answer to presenting into no area.
	//
	// No frame is begun with the frame timer, because none is published:
	// the restore arrives as on_resuming, whose discontinuity is what the
	// first frame back is measured from. That same reset drops whatever the
	// clock held toward the next step, so coming back runs no catch-up
	// (APPLICATION.md#8).
	std::chrono::nanoseconds Application::tick_minimized()
	{
		std::ignore = this->run_owed_updates();
		return minimized_wait(this->timer_->GetLeftOverTicks(),
			this->timer_->GetTargetElapsedTicks());
	}

	int Application::run_owed_updates()
	{
		const std::uint64_t steps_before = this->timer_->GetFrameCount();
		this->timer_->Tick([&]() { this->update(); });
		this->step_position_ = labrador::step_position(
			this->timer_->GetFrameCount(), this->timer_->GetLeftOverTicks(),
			this->timer_->GetTargetElapsedTicks());
		return static_cast<int>(this->timer_->GetFrameCount() - steps_before);
	}

	void Application::update()
	{
		// The step this update runs, already counted by the timer, so that a
		// drawable recording it here can tell in draw() whether it was stepped
		// on the latest one (step_position, application.h).
		this->step_position_ = labrador::step_position(
			this->timer_->GetFrameCount(), 0, this->timer_->GetTargetElapsedTicks());

		// Before anything reads it, and on every update whatever is running.
		// That is what makes "down now, up last update" true - gamepads.h says
		// why the engine polls and a game does not.
		//
		// Every device together, and in one place, so that a poll boundary
		// means the same thing to every device. A keyboard polled somewhere
		// else in the update would put its edges half an update away from the
		// pads', and a game reading both would see a stick and a key pressed
		// between the same two polls report on different updates.
		this->gamepads_->poll();
		this->window_->refresh_key_labels();
		this->keyboard_->poll();
		this->mouse_->poll();
		this->touch_->poll();

		StateContext::update(
			static_cast<float>(this->timer_->GetElapsedSeconds()));
		this->audio_device_->update();
	}

	void Application::render(FrameMarks& marks)
	{
		// Nothing to draw before the first update has run.
		if (this->timer_->GetFrameCount() == 0)
		{
			return;
		}

		// The whole frame, and the only place it is spelt out. The state
		// declares its views and fills them; recording, executing and releasing
		// the per-view command lists is submit()'s business, in one copy,
		// behind the seam.
		this->window_->prepare_frame();
		this->renderer_->begin_frame();
		marks.frame_begun = std::chrono::steady_clock::now();

		this->renderer_->begin_marker(L"Render");
		StateContext::draw(*this->renderer_);
		marks.drawn = std::chrono::steady_clock::now();
		this->renderer_->submit();
		this->renderer_->end_marker();
		marks.submitted = std::chrono::steady_clock::now();

		this->renderer_->end_frame();
		if (this->frame_timings_.frame == 0)
		{
			marks.first_completed_frame_utc = std::chrono::system_clock::now();
		}
		marks.frame_ended = std::chrono::steady_clock::now();
		this->window_->frame_completed();

		// Last, so a frame that threw anywhere above publishes nothing.
		this->frame_timer_.publish(marks, this->frame_timings_);
	}

	void Application::set_input_focus(bool focused) const
	{
		// Losing it is the load-bearing direction. A key or a button held when
		// the window goes away has its release delivered to whatever took the
		// foreground, so a device that kept the bit set would hold it until
		// the player pressed and released that key again - which is a
		// character walking left forever after an alt-tab.
		if (this->keyboard_)
		{
			this->keyboard_->set_focused(focused);
		}
		if (this->mouse_)
		{
			this->mouse_->set_focused(focused);
		}
	}

	// ALL FOUR SAY THE SAME THING TO THE STACK, and notify_activation is what
	// makes four into two: alt-tab and then minimise is two of these firing
	// with one piece of news in them, and the repeat is dropped there.
	//
	// THE STATES ARE TOLD WHILE EVERY SERVICE IS STILL BEHAVING NORMALLY. A
	// state's on_deactivated is a game's own code and will stop a looping
	// voice or pause a clock, so going away it speaks after the input devices
	// are settled and before the audio engine is suspended under it; coming
	// back it speaks last of all, into a shell that has finished becoming what
	// it is about to describe. It is the same rule that makes ~Application
	// drain the stack first: a state gets to run against live services or it
	// does not get to run.

	void Application::settle_presence()
	{
		const bool present = this->foreground_ && this->shown_;
		if (this->gamepad_reader_)
		{
			if (present)
			{
				this->gamepad_reader_->resume();
			}
			else
			{
				this->gamepad_reader_->suspend();
			}
		}
		this->set_input_focus(present && this->has_keyboard_);
		if (this->touch_)
		{
			this->touch_->set_focused(present);
		}
		this->notify_activation(present);
	}

	void Application::on_activated()
	{
		this->foreground_ = true;
		this->settle_presence();
	}

	void Application::on_deactivated()
	{
		this->foreground_ = false;
		this->settle_presence();
	}

	void Application::on_suspending()
	{
		this->shown_ = false;
		this->settle_presence();
		if (this->audio_device_)
		{
			this->audio_device_->suspend();
		}
	}

	void Application::on_resuming()
	{
		this->reset_elapsed_time();
		this->shown_ = true;
		if (this->audio_device_)
		{
			this->audio_device_->resume();
		}
		this->settle_presence();
	}

	void Application::on_keyboard_gained()
	{
		this->has_keyboard_ = true;
		this->set_input_focus(this->foreground_ && this->shown_);
	}

	void Application::on_keyboard_lost()
	{
		this->has_keyboard_ = false;
		this->set_input_focus(false);
	}

	void Application::on_fullscreen_changed(bool fullscreen)
	{
		this->options_.fullscreen = fullscreen;
	}

	bool Application::on_close_requested()
	{
		return this->notify_close_requested();
	}

	void Application::on_closed()
	{
		// The destructor's work, which in a browser nothing else does: the
		// states first, for the reason ~Application gives, then the services in
		// reverse declaration order. The window stays: it called this, it is
		// closed and it listens to nothing. The Application is left with no
		// services, which nothing reaches, since its loop and every callback
		// into it have stopped.
		this->initialized_ = false;
		this->clear();
		if (this->audio_device_)
		{
			this->audio_device_->suspend();
		}
		this->touch_.reset();
		this->mouse_.reset();
		this->keyboard_.reset();
		this->gamepads_.reset();
		this->gamepad_reader_.reset();
		this->partitioner_.reset();
		this->thread_pool_.reset();
		this->viewport_manager_.reset();
		this->resolution_manager_.reset();
		this->resource_loader_.reset();
		this->audio_resources_.reset();
		this->renderer_.reset();
		this->render_resources_.reset();
		this->audio_device_.reset();
	}

	void Application::on_window_moved() const
	{
		if (!this->renderer_)
		{
			return;
		}
		const Vector2F size = this->renderer_->back_buffer_size();
		std::ignore = this->renderer_->window_size_changed(
			static_cast<int>(size.x), static_cast<int>(size.y));
	}

	void Application::on_window_size_changed(int width, int height)
	{
		// THE LAYOUT SIZE FIRST. Every way a window can change size arrives
		// here - set_resolution, set_fullscreen, and a user dragging an edge,
		// which no game asked for at all - and the layout has to hear it as
		// well as the renderer. A ResolutionManager still reporting the last
		// requested preset would have ViewportManager lay out every viewport
		// and divider for that size while the game draws into a larger back
		// buffer, leaving the rest of the window cleared black.
		//
		// `width` and `height` are CLIENT pixels: WM_SIZE's lParam is the client
		// area, and the WM_EXITSIZEMOVE path uses GetClientRect. So no frame
		// arithmetic belongs here - that is the Window's job, on the way in
		// (window.h, WindowOptions::client_size).
		//
		// Exactly, not through the coercing overload. See
		// ResolutionManager::set_resolution_exactly: the enum-converting path
		// answers 720p for any size outside its four presets, which would make
		// this line a no-op that looks like a fix.
		this->resolution_manager_->set_resolution_exactly(
			Vector2I(width, height));

		if (this->renderer_)
		{
			std::ignore = this->renderer_->window_size_changed(width, height);
		}
		this->notify_window_size_changed(width, height);
	}

	void Application::on_device_lost()
	{
		// Only the resources the device holds. Audio is not one, and objects
		// hold borrowed SoundBank pointers across a device loss. The sprite
		// batches and the sampler states belong to the renderer, which has
		// already released them by the time this is called.
		//
		// Which resources those are is the table's business, not the shell's.
		// Naming textures and fonts here would have the shell know both what
		// kinds of resource the backend keeps and that there are exactly two of
		// them.
		this->render_resources_->release_device_resources();
	}

	void Application::on_device_restored()
	{
		// Reload the GPU-side assets into the existing RenderResources, so every
		// borrowed SpriteSheet* and SoundBank* stays valid.
		//
		// Nothing re-seats a device here. The restore hands back a different
		// one, and telling the loader so would be an ordering only this line
		// knew about. The factory reads the device off the renderer as it
		// builds, so the new device is simply what is there.
		//
		// The white texture first and whether or not a manifest was loaded,
		// because the shell put it there and no manifest names it.
		add_white_texture(*this->renderer_, *this->render_resources_);
		restore_render_targets(*this->renderer_, *this->render_resources_);

		if (this->content_loaded_)
		{
			this->resource_loader_->reload_device_resources();
		}
	}

	Renderer* Application::renderer() const
	{
		return this->renderer_.get();
	}
	RenderResources* Application::render_resources() const
	{
		return this->render_resources_.get();
	}
	AudioDevice* Application::audio_device() const
	{
		return this->audio_device_.get();
	}
	AudioResources* Application::audio_resources() const
	{
		return this->audio_resources_.get();
	}
	ResourceLoader* Application::resource_loader() const
	{
		return this->resource_loader_.get();
	}
	ResolutionManager* Application::resolution_manager() const
	{
		return this->resolution_manager_.get();
	}
	ViewportManager* Application::viewport_manager() const
	{
		return this->viewport_manager_.get();
	}
	ThreadPool* Application::thread_pool() const
	{
		return this->thread_pool_.get();
	}
	const Partitioner* Application::partitioner() const
	{
		return this->partitioner_.get();
	}
	// THE FORWARDERS, AND NOT ONE DECISION IN THEM, which is the point. The
	// window decided what the message was; the device decides what a frame of
	// them adds up to; the game decides what it means. Anything that looked
	// like policy appearing in this block - a key that opens a menu, a click
	// that selects - would be engine code answering a question the boundary
	// gives to the game (T1).
	//
	// The null guards are not defensive habit. Messages arrive during
	// create_window, which runs before create_services, so the first
	// WM_MOUSEMOVE of the process genuinely can land before there is a Mouse
	// to land in.
	void Application::on_key_down(Key key) const
	{
		if (this->keyboard_)
		{
			this->keyboard_->on_key_down(key);
		}
	}

	void Application::on_key_up(Key key) const
	{
		if (this->keyboard_)
		{
			this->keyboard_->on_key_up(key);
		}
	}

	void Application::on_text(char32_t codepoint) const
	{
		if (this->keyboard_)
		{
			this->keyboard_->on_text(codepoint);
		}
	}

	void Application::on_key_label(Key key, std::string_view label) const
	{
		if (this->keyboard_)
		{
			this->keyboard_->on_key_label(key, label);
		}
	}

	void Application::on_key_labels_invalidated() const
	{
		if (this->keyboard_)
		{
			this->keyboard_->on_key_labels_invalidated();
		}
	}

	void Application::on_mouse_move(int x, int y) const
	{
		if (this->mouse_)
		{
			this->mouse_->on_move(Vector2I(x, y));
		}
	}

	void Application::on_mouse_button_down(MouseButton button) const
	{
		if (this->mouse_)
		{
			this->mouse_->on_button_down(button);
		}
	}

	void Application::on_mouse_button_up(MouseButton button) const
	{
		if (this->mouse_)
		{
			this->mouse_->on_button_up(button);
		}
	}

	void Application::on_mouse_capture_lost() const
	{
		if (this->mouse_)
		{
			this->mouse_->cancel_buttons();
		}
	}

	void Application::on_mouse_wheel(float notches) const
	{
		if (this->mouse_)
		{
			this->mouse_->on_wheel(notches);
		}
	}

	void Application::on_mouse_wheel_horizontal(float notches) const
	{
		if (this->mouse_)
		{
			this->mouse_->on_wheel_horizontal(notches);
		}
	}

	void Application::on_touch_down(uint32_t point, int x, int y) const
	{
		if (this->touch_)
		{
			this->touch_->on_down(point, Vector2I(x, y));
		}
	}

	void Application::on_touch_move(uint32_t point, int x, int y) const
	{
		if (this->touch_)
		{
			this->touch_->on_move(point, Vector2I(x, y));
		}
	}

	void Application::on_touch_up(uint32_t point, int x, int y) const
	{
		if (this->touch_)
		{
			this->touch_->on_up(point, Vector2I(x, y));
		}
	}

	void Application::on_touch_cancel(uint32_t point) const
	{
		if (this->touch_)
		{
			this->touch_->on_cancel(point);
		}
	}

	Keyboard* Application::keyboard() const
	{
		return this->keyboard_.get();
	}

	Mouse* Application::mouse() const
	{
		return this->mouse_.get();
	}

	Touch* Application::touch() const
	{
		return this->touch_.get();
	}

	Gamepads* Application::gamepads() const
	{
		return this->gamepads_.get();
	}
	void* Application::window() const
	{
		return this->window_ ? this->window_->handle() : nullptr;
	}

	WindowDisplayInfo Application::display_info() const
	{
		return this->window_ ? this->window_->display_info() : WindowDisplayInfo{};
	}

}
