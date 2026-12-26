#include "engine/app/window.h"
#include "engine/app/key_label_filter.h"
#include "engine/app/modifier_sides.h"
#include "engine/app/sdl3/sdl_keys.h"
#include "engine/app/sdl3/touch_tracker.h"
#include "engine/app/sdl3/window_cursor.h"
#include "engine/core/utf8.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_pen.h>
#include <SDL3/SDL_touch.h>
#include <SDL3/SDL_video.h>
#if defined(_WIN32)
#include <SDL3/SDL_properties.h>
#include <Windows.h>
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace labrador
{
	namespace
	{
		struct SdlVideoSubsystem
		{
			bool initialized = false;

			SdlVideoSubsystem()
			{
				// Window lifetime is managed explicitly through WindowNotify
				// rather than SDL's automatic quit-on-last-window event.
				static_cast<void>(SDL_SetHint(
					SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0"));
				// Keep raw touch contacts separate from synthesized mouse events
				// so touch and pointer handlers never double-dispatch input.
				static_cast<void>(SDL_SetHint(
					SDL_HINT_TOUCH_MOUSE_EVENTS, "0"));
				// Keep direct stylus/pen input mouse-only rather than also
				// emitting synthesized touch events.
				static_cast<void>(SDL_SetHint(
					SDL_HINT_PEN_TOUCH_EVENTS, "0"));
				this->initialized = SDL_InitSubSystem(SDL_INIT_VIDEO);
				if (!this->initialized)
				{
					throw std::runtime_error(
						std::string("SDL_InitSubSystem(SDL_INIT_VIDEO) failed: ") +
						SDL_GetError());
				}
			}

			~SdlVideoSubsystem()
			{
				if (this->initialized)
				{
					SDL_QuitSubSystem(SDL_INIT_VIDEO);
					if (SDL_WasInit(0u) == 0u)
					{
						SDL_Quit();
					}
				}
			}

			SdlVideoSubsystem(const SdlVideoSubsystem&) = delete;
			SdlVideoSubsystem& operator=(const SdlVideoSubsystem&) = delete;
		};

		bool is_valid_key_label(std::string_view label) noexcept
		{
			if (label.empty())
			{
				return false;
			}
			bool visible = false;
			std::size_t index = 0u;
			while (index < label.size())
			{
				const std::size_t start = index;
				const char32_t point = next_utf8_code_point(label, index);
				if (point == 0xFFFDu &&
					label.substr(start, index - start) != "\xEF\xBF\xBD")
				{
					return false;
				}
				if (detail::is_key_label_control(point))
				{
					return false;
				}
				visible = visible || point != U' ';
			}
			return visible;
		}

		void validate_window_icon_resource(
			const std::optional<std::wstring>& resource)
		{
			if (!resource.has_value())
			{
				return;
			}
			if (resource->empty())
			{
				throw std::invalid_argument(
					"Window icon resource name must not be empty.");
			}
			if (resource->find(L'\0') != std::wstring::npos)
			{
				throw std::invalid_argument(
					"Window icon resource name must not contain embedded NUL.");
			}
		}

		bool SDLCALL drop_window_event(void* userdata, SDL_Event* event)
		{
			const SDL_WindowID target_id =
				*static_cast<const SDL_WindowID*>(userdata);
			if (event->type >= SDL_EVENT_WINDOW_FIRST &&
				event->type <= SDL_EVENT_WINDOW_LAST &&
				event->window.windowID == target_id)
			{
				return false;
			}
			return true;
		}

		int wait_milliseconds(std::chrono::nanoseconds wait)
		{
			if (wait <= std::chrono::nanoseconds::zero())
			{
				return 0;
			}
			const std::chrono::milliseconds rounded =
				std::chrono::ceil<std::chrono::milliseconds>(wait);
			const long long clamped = std::clamp<long long>(rounded.count(), 1LL, 1000LL);
			return static_cast<int>(clamped);
		}
	}

	struct Window::Impl
	{
		SdlVideoSubsystem subsystem;
		SDL_Window* window = nullptr;
		SDL_WindowID window_id = 0u;
		SdlWindowCursor cursor;
		WindowNotify* notify = nullptr;

		bool visible = true;
		bool defer_show = false;
		bool shown = false;
		bool fullscreen = false;
		bool minimized = false;
		bool focused = false;

		bool closed = false;
		bool close_guard = false;
		int exit_code = 0;
		int held_buttons = 0;
		int last_pixel_width = 0;
		int last_pixel_height = 0;
		int min_window_width = 320;
		int min_window_height = 200;
		Vector2I requested_client_size = Vector2I(1280, 720);
		std::exception_ptr failure;
		ModifierSides modifiers;
		bool key_labels_dirty = true;
		SdlTouchTracker touches;

		~Impl()
		{
			this->destroy_window();
		}

		void close_window()
		{
			if (this->closed)
			{
				return;
			}
			this->closed = true;
			if (this->held_buttons > 0)
			{
				this->held_buttons = 0;
				static_cast<void>(SDL_CaptureMouse(false));
			}
			this->cursor.destroy(this->window);
			if (this->window != nullptr)
			{
				static_cast<void>(SDL_StopTextInput(this->window));
				static_cast<void>(SDL_HideWindow(this->window));
			}
			this->shown = false;
			if (this->window_id != 0u)
			{
				SDL_WindowID target_id = this->window_id;
				SDL_FilterEvents(drop_window_event, &target_id);
			}
			this->window_id = 0u;
			this->modifiers.clear();
			this->touches.clear();
		}

		void destroy_window()
		{
			this->close_window();
			if (this->window != nullptr)
			{
				SDL_DestroyWindow(this->window);
				this->window = nullptr;
			}
			SDL_FlushEvent(SDL_EVENT_QUIT);
		}

		Vector2I logical_size_for_pixels(int pixel_width,
			int pixel_height) const
		{
			if (this->window == nullptr)
			{
				return Vector2I(std::max(pixel_width, 1),
					std::max(pixel_height, 1));
			}
			const float raw_density = SDL_GetWindowPixelDensity(this->window);
			const float density = raw_density > 0.0f ? raw_density : 1.0f;
			const int logical_w = std::max(1,
				static_cast<int>(std::lround(
					static_cast<float>(pixel_width) / density)));
			const int logical_h = std::max(1,
				static_cast<int>(std::lround(
					static_cast<float>(pixel_height) / density)));
			return Vector2I(logical_w, logical_h);
		}

		void size_to_monitor_bounds() const
		{
			if (this->window == nullptr)
			{
				return;
			}
			SDL_DisplayID display_id = SDL_GetDisplayForWindow(this->window);
			if (display_id == 0u)
			{
				display_id = SDL_GetPrimaryDisplay();
			}
			if (display_id == 0u)
			{
				throw std::runtime_error(
					"SDL_GetPrimaryDisplay failed: no display available for fullscreen sizing.");
			}
			SDL_Rect bounds = {};
			if (!SDL_GetDisplayBounds(display_id, &bounds) ||
				bounds.w <= 0 || bounds.h <= 0)
			{
				throw std::runtime_error(
					std::string("SDL_GetDisplayBounds failed: ") + SDL_GetError());
			}
			static_cast<void>(SDL_SetWindowPosition(
				this->window, bounds.x, bounds.y));
			static_cast<void>(SDL_SetWindowSize(
				this->window, bounds.w, bounds.h));
		}

		void report_pixel_size_guarded(bool force)
		{
			try
			{
				this->report_pixel_size(force);
			}
			catch (...)
			{
				this->failure = std::current_exception();
				this->destroy_window();
				throw;
			}
		}

		void report_pixel_size(bool force)
		{
			if (this->window == nullptr || this->notify == nullptr ||
				this->closed)
			{
				return;
			}
			int pixel_width = 0;
			int pixel_height = 0;
			SDL_GetWindowSizeInPixels(this->window, &pixel_width, &pixel_height);
			if (pixel_width <= 0 || pixel_height <= 0)
			{
				return;
			}
			if (!force && pixel_width == this->last_pixel_width &&
				pixel_height == this->last_pixel_height)
			{
				return;
			}
			this->last_pixel_width = pixel_width;
			this->last_pixel_height = pixel_height;
			this->notify->on_window_size_changed(pixel_width, pixel_height);
		}

		void resume_from_minimized()
		{
			if (!this->minimized)
			{
				return;
			}
			this->minimized = false;
			this->report_pixel_size(false);
			if (this->closed || this->window == nullptr ||
				this->notify == nullptr)
			{
				return;
			}
			this->cursor.apply_confinement(this->window, this->focused,
				this->shown, this->minimized);
			this->notify->on_resuming();
		}

		void apply_cursor_confinement() const
		{
			this->cursor.apply_confinement(this->window, this->focused,
				this->shown, this->minimized);
		}

		void release_mouse_capture()
		{
			if (this->held_buttons > 0)
			{
				this->held_buttons = 0;
				static_cast<void>(SDL_CaptureMouse(false));
				this->notify->on_mouse_capture_lost();
			}
		}

		void scale_mouse_to_pixels(float logical_x, float logical_y,
			int& pixel_x, int& pixel_y) const
		{
			int window_width = 0;
			int window_height = 0;
			int pixel_width = 0;
			int pixel_height = 0;
			SDL_GetWindowSize(this->window, &window_width, &window_height);
			SDL_GetWindowSizeInPixels(this->window, &pixel_width, &pixel_height);
			const float scale_x = window_width > 0
				? static_cast<float>(pixel_width) / static_cast<float>(window_width)
				: 1.0f;
			const float scale_y = window_height > 0
				? static_cast<float>(pixel_height) / static_cast<float>(window_height)
				: 1.0f;
			pixel_x = static_cast<int>(std::lround(logical_x * scale_x));
			pixel_y = static_cast<int>(std::lround(logical_y * scale_y));
		}

		void on_window_event(const SDL_Event& event)
		{
			switch (event.type)
			{
			case SDL_EVENT_QUIT:
			case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
				if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
					event.window.windowID != this->window_id)
				{
					return;
				}
				// Re-entrancy guard: on_close_requested() may pump events or
				// trigger teardown while this handler is already active.
				if (this->close_guard)
				{
					return;
				}
				this->close_guard = true;
				try
				{
					const bool allow = this->notify->on_close_requested();
					this->close_guard = false;
					if (allow)
					{
						this->close_window();
					}
				}
				catch (...)
				{
					this->close_guard = false;
					throw;
				}
				return;

			case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
			case SDL_EVENT_WINDOW_RESIZED:
				if (event.window.windowID != this->window_id)
				{
					return;
				}
				if (!this->minimized)
				{
					this->apply_cursor_confinement();
					this->report_pixel_size(false);
				}
				return;

			case SDL_EVENT_WINDOW_MOVED:
				if (event.window.windowID != this->window_id)
				{
					return;
				}
				this->notify->on_window_moved();
				return;

			case SDL_EVENT_WINDOW_MINIMIZED:
				if (event.window.windowID != this->window_id)
				{
					return;
				}
				if (!this->minimized)
				{
					this->minimized = true;
					this->modifiers.clear();
					this->touches.clear();
					this->release_mouse_capture();
					if (this->closed)
					{
						return;
					}
					this->apply_cursor_confinement();
					this->notify->on_suspending();
				}
				return;

			case SDL_EVENT_WINDOW_RESTORED:
			case SDL_EVENT_WINDOW_MAXIMIZED:
				if (event.window.windowID != this->window_id)
				{
					return;
				}
				this->resume_from_minimized();
				return;

			case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
				if (event.window.windowID != this->window_id)
				{
					return;
				}
				this->fullscreen = true;
				if (this->minimized)
				{
					this->resume_from_minimized();
					if (this->closed || this->notify == nullptr)
					{
						return;
					}
				}
				else
				{
					this->apply_cursor_confinement();
				}
				this->notify->on_fullscreen_changed(true);
				return;

			case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
				if (event.window.windowID != this->window_id)
				{
					return;
				}
				this->fullscreen = false;
				this->apply_cursor_confinement();
				this->notify->on_fullscreen_changed(false);
				return;

			case SDL_EVENT_WINDOW_MOUSE_ENTER:
				if (event.window.windowID != this->window_id)
				{
					return;
				}
				this->cursor.apply_shape(this->window);
				this->cursor.apply_visibility(this->window);
				return;

			case SDL_EVENT_WINDOW_FOCUS_GAINED:
				if (event.window.windowID != this->window_id)
				{
					return;
				}
				this->focused = true;
				this->key_labels_dirty = true;
				this->apply_cursor_confinement();
				this->notify->on_activated();
				return;

			case SDL_EVENT_WINDOW_FOCUS_LOST:
				if (event.window.windowID != this->window_id)
				{
					return;
				}
				this->focused = false;
				this->modifiers.clear();
				this->touches.clear();
				this->release_mouse_capture();
				if (this->closed)
				{
					return;
				}
				this->apply_cursor_confinement();
				this->notify->on_deactivated();
				return;

			case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
				if (event.window.windowID != this->window_id)
				{
					return;
				}
				{
					const Vector2I logical_min = this->logical_size_for_pixels(
						this->min_window_width, this->min_window_height);
					static_cast<void>(SDL_SetWindowMinimumSize(
						this->window, logical_min.x, logical_min.y));
					this->apply_cursor_confinement();
				}
				return;

			default:
				return;
			}
		}

		void on_key_event(const SDL_Event& event)
		{
			if (event.key.windowID != this->window_id)
			{
				return;
			}
			const Key key = key_from_sdl_scancode(event.key.scancode);
			if (key == Key::none)
			{
				return;
			}
			const bool down = event.type == SDL_EVENT_KEY_DOWN;
			const bool right = is_right_sdl_modifier(event.key.scancode);
			// ModifierSides suppresses duplicate generic transitions when both
			// left and right halves of the same modifier are held.
			if (!this->modifiers.update(key, right, down))
			{
				return;
			}
			if (down)
			{
				this->notify->on_key_down(key);
			}
			else
			{
				this->notify->on_key_up(key);
			}
		}

		void on_text_event(const SDL_Event& event)
		{
			if (this->closed || this->window == nullptr ||
				event.text.windowID != this->window_id ||
				event.text.text == nullptr)
			{
				return;
			}
			const std::string_view text(event.text.text);
			std::size_t index = 0u;
			while (index < text.size())
			{
				if (this->closed || this->window == nullptr)
				{
					break;
				}
				const char32_t code_point = next_utf8_code_point(text, index);
				this->notify->on_text(code_point);
			}
		}

		void on_mouse_event(const SDL_Event& event)
		{
			switch (event.type)
			{
			case SDL_EVENT_MOUSE_MOTION:
			{
				if (event.motion.windowID != this->window_id ||
					event.motion.which == SDL_TOUCH_MOUSEID)
				{
					return;
				}
				int pixel_x = 0;
				int pixel_y = 0;
				this->scale_mouse_to_pixels(event.motion.x, event.motion.y,
					pixel_x, pixel_y);
				this->notify->on_mouse_move(pixel_x, pixel_y);
				return;
			}

			case SDL_EVENT_MOUSE_BUTTON_DOWN:
			case SDL_EVENT_MOUSE_BUTTON_UP:
			{
				if (event.button.windowID != this->window_id ||
					event.button.which == SDL_TOUCH_MOUSEID)
				{
					return;
				}
				const std::optional<MouseButton> button =
					mouse_button_from_sdl(event.button.button);
				if (!button.has_value())
				{
					return;
				}
				if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
				{
					if (this->held_buttons == 0)
					{
						static_cast<void>(SDL_CaptureMouse(true));
					}
					++this->held_buttons;
					this->notify->on_mouse_button_down(*button);
				}
				else
				{
					if (this->held_buttons > 0)
					{
						--this->held_buttons;
						if (this->held_buttons == 0)
						{
							static_cast<void>(SDL_CaptureMouse(false));
						}
					}
					this->notify->on_mouse_button_up(*button);
				}
				return;
			}

			case SDL_EVENT_MOUSE_WHEEL:
				if (event.wheel.windowID != this->window_id ||
					event.wheel.which == SDL_TOUCH_MOUSEID)
				{
					return;
				}
				if (event.wheel.y != 0.0f)
				{
					this->notify->on_mouse_wheel(event.wheel.y);
				}
				if (this->closed)
				{
					return;
				}
				if (event.wheel.x != 0.0f)
				{
					this->notify->on_mouse_wheel_horizontal(event.wheel.x);
				}
				return;

			default:
				return;
			}
		}

		void on_touch_event(const SDL_Event& event)
		{
			// Ignore indirect trackpad gestures and mouse-synthesized contacts;
			// only direct touchscreen devices map onto engine touch points.
			// Check windowID only on finger-down so motion/up/cancel still
			// reach contacts that dragged outside this window.
			if ((event.type == SDL_EVENT_FINGER_DOWN &&
					event.tfinger.windowID != this->window_id) ||
				event.tfinger.touchID == SDL_MOUSE_TOUCHID ||
				event.tfinger.touchID == SDL_PEN_TOUCHID ||
				SDL_GetTouchDeviceType(event.tfinger.touchID) !=
					SDL_TOUCH_DEVICE_DIRECT)
			{
				return;
			}
			const std::uint64_t touch_id =
				static_cast<std::uint64_t>(event.tfinger.touchID);
			const std::uint64_t finger_id =
				static_cast<std::uint64_t>(event.tfinger.fingerID);
			if (event.type == SDL_EVENT_FINGER_CANCELED)
			{
				const std::optional<std::uint32_t> point =
					this->touches.take(touch_id, finger_id);
				if (point.has_value())
				{
					this->notify->on_touch_cancel(*point);
				}
				return;
			}
			int pixel_width = 0;
			int pixel_height = 0;
			SDL_GetWindowSizeInPixels(this->window, &pixel_width, &pixel_height);
			const int pixel_x = static_cast<int>(
				std::lround(event.tfinger.x * static_cast<float>(pixel_width)));
			const int pixel_y = static_cast<int>(
				std::lround(event.tfinger.y * static_cast<float>(pixel_height)));
			if (event.type == SDL_EVENT_FINGER_DOWN)
			{
				const std::uint32_t point =
					this->touches.find_or_add(touch_id, finger_id);
				this->notify->on_touch_down(point, pixel_x, pixel_y);
			}
			else if (event.type == SDL_EVENT_FINGER_MOTION)
			{
				const std::optional<std::uint32_t> point =
					this->touches.find(touch_id, finger_id);
				if (point.has_value())
				{
					this->notify->on_touch_move(*point, pixel_x, pixel_y);
				}
			}
			else
			{
				const std::optional<std::uint32_t> point =
					this->touches.take(touch_id, finger_id);
				if (point.has_value())
				{
					this->notify->on_touch_up(*point, pixel_x, pixel_y);
				}
			}
		}

		void dispatch_event(const SDL_Event& event)
		{
			if (this->closed || this->notify == nullptr || this->window == nullptr)
			{
				return;
			}

			switch (event.type)
			{
			case SDL_EVENT_QUIT:
			case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
			case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
			case SDL_EVENT_WINDOW_RESIZED:
			case SDL_EVENT_WINDOW_MOVED:
			case SDL_EVENT_WINDOW_MINIMIZED:
			case SDL_EVENT_WINDOW_RESTORED:
			case SDL_EVENT_WINDOW_MAXIMIZED:
			case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
			case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
			case SDL_EVENT_WINDOW_MOUSE_ENTER:
			case SDL_EVENT_WINDOW_FOCUS_GAINED:
			case SDL_EVENT_WINDOW_FOCUS_LOST:
			case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
				this->on_window_event(event);
				return;

			case SDL_EVENT_KEYMAP_CHANGED:
				this->key_labels_dirty = true;
				return;

			case SDL_EVENT_KEY_DOWN:
			case SDL_EVENT_KEY_UP:
				this->on_key_event(event);
				return;

			case SDL_EVENT_TEXT_INPUT:
				this->on_text_event(event);
				return;

			case SDL_EVENT_MOUSE_MOTION:
			case SDL_EVENT_MOUSE_BUTTON_DOWN:
			case SDL_EVENT_MOUSE_BUTTON_UP:
			case SDL_EVENT_MOUSE_WHEEL:
				this->on_mouse_event(event);
				return;

			case SDL_EVENT_FINGER_DOWN:
			case SDL_EVENT_FINGER_MOTION:
			case SDL_EVENT_FINGER_UP:
			case SDL_EVENT_FINGER_CANCELED:
				this->on_touch_event(event);
				return;

			default:
				return;
			}
		}
	};

	Window::Window(const WindowOptions& options, WindowNotify* notify) :
		Window(options, notify, false)
	{
	}

	Window::Window(const WindowOptions& options, WindowNotify* notify,
		bool defer_show)
	{
		Window::validate_cursor_shape(options.cursor_shape);
		validate_window_icon_resource(options.window_icon_resource);
		const std::string title = utf8_from_wide(options.window_title);

		this->impl_ = std::make_unique<Impl>();
		this->impl_->notify = notify;
		this->impl_->visible = options.visible;
		this->impl_->defer_show = defer_show;
		this->impl_->fullscreen = options.fullscreen;
		this->impl_->min_window_width = options.min_window_width;
		this->impl_->min_window_height = options.min_window_height;
		this->impl_->cursor.init(options.cursor_visible,
			options.cursor_confined);

		SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN |
			SDL_WINDOW_HIGH_PIXEL_DENSITY;
#if defined(LABRADOR_RENDER_GL)
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,
			SDL_GL_CONTEXT_PROFILE_CORE);
#if defined(__APPLE__)
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS,
			SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
#endif
		SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
		SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
		SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
		SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
		SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
		flags |= SDL_WINDOW_OPENGL;
#elif defined(LABRADOR_RENDER_VULKAN)
		flags |= SDL_WINDOW_VULKAN;
#endif

		const int width = std::max(options.client_size.x, options.min_window_width);
		const int height = std::max(options.client_size.y, options.min_window_height);
		this->impl_->requested_client_size = Vector2I(width, height);
		this->impl_->window = SDL_CreateWindow(title.c_str(), width, height, flags);
		if (this->impl_->window == nullptr)
		{
			throw std::runtime_error(
				std::string("SDL_CreateWindow failed: ") + SDL_GetError());
		}

		this->impl_->window_id = SDL_GetWindowID(this->impl_->window);
#if defined(_WIN32)
		{
			const bool requested = options.window_icon_resource.has_value();
			const wchar_t* name = requested
				? options.window_icon_resource->c_str()
				: L"IDI_ICON";
			const HICON icon = LoadIconW(GetModuleHandleW(nullptr), name);
			const DWORD error = GetLastError();
			if (requested && icon == nullptr)
			{
				throw std::runtime_error(
					"Could not load explicitly requested window icon resource '" +
					utf8_from_wide(*options.window_icon_resource) +
					"' from the process executable (Win32 error " +
					std::to_string(error) + ").");
			}
			if (icon != nullptr)
			{
				const HWND hwnd = static_cast<HWND>(SDL_GetPointerProperty(
					SDL_GetWindowProperties(this->impl_->window),
					SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
				if (hwnd != nullptr)
				{
					SendMessageW(hwnd, WM_SETICON, ICON_BIG,
						reinterpret_cast<LPARAM>(icon));
					SendMessageW(hwnd, WM_SETICON, ICON_SMALL,
						reinterpret_cast<LPARAM>(icon));
				}
			}
		}
#endif
		const float raw_density = SDL_GetWindowPixelDensity(this->impl_->window);
		const float density = raw_density > 0.0f ? raw_density : 1.0f;
		const Vector2I logical_min = this->impl_->logical_size_for_pixels(
			options.min_window_width, options.min_window_height);
		static_cast<void>(SDL_SetWindowMinimumSize(this->impl_->window,
			logical_min.x, logical_min.y));
		if (density != 1.0f)
		{
			const Vector2I logical_size = this->impl_->logical_size_for_pixels(
				width, height);
			static_cast<void>(SDL_SetWindowSize(this->impl_->window,
				logical_size.x, logical_size.y));
			static_cast<void>(SDL_SyncWindow(this->impl_->window));
		}
		this->impl_->cursor.set_shape(this->impl_->window, options.cursor_shape);
		this->impl_->cursor.apply_visibility(this->impl_->window);
		static_cast<void>(SDL_StartTextInput(this->impl_->window));

		if (options.visible && options.fullscreen)
		{
			static_cast<void>(SDL_SetWindowBordered(this->impl_->window, false));
			this->impl_->size_to_monitor_bounds();
			static_cast<void>(SDL_SyncWindow(this->impl_->window));
		}

		if (options.visible && !defer_show)
		{
			if (options.fullscreen)
			{
				if (!SDL_SetWindowFullscreen(this->impl_->window, true))
				{
					this->impl_->fullscreen = false;
					static_cast<void>(SDL_SetWindowBordered(this->impl_->window, true));
					const Vector2I logical_size =
						this->impl_->logical_size_for_pixels(width, height);
					static_cast<void>(SDL_SetWindowSize(this->impl_->window,
						logical_size.x, logical_size.y));
					static_cast<void>(SDL_SyncWindow(this->impl_->window));
					if (this->impl_->notify != nullptr)
					{
						this->impl_->notify->on_fullscreen_changed(false);
					}
				}
				else
				{
					static_cast<void>(SDL_SyncWindow(this->impl_->window));
				}
			}
			if (!this->impl_->closed && this->impl_->window != nullptr)
			{
				static_cast<void>(SDL_ShowWindow(this->impl_->window));
				this->impl_->shown = true;
				this->impl_->apply_cursor_confinement();
				this->impl_->report_pixel_size(true);
			}
		}
		else if (options.visible && defer_show)
		{
			this->impl_->report_pixel_size(true);
		}
	}

	Window::~Window() = default;

	void* Window::handle() const
	{
		return this->impl_->closed ? nullptr : this->impl_->window;
	}

	WindowDisplayInfo Window::display_info() const
	{
		WindowDisplayInfo info;
		if (this->impl_->closed || this->impl_->window == nullptr)
		{
			return info;
		}
		const SDL_DisplayID display_id =
			SDL_GetDisplayForWindow(this->impl_->window);
		if (display_id == 0u)
		{
			return info;
		}
		const char* name = SDL_GetDisplayName(display_id);
		if (name != nullptr)
		{
			info.monitor_id = name;
		}
		const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(display_id);
		if (mode != nullptr && mode->refresh_rate > 1.0f)
		{
			const int hz = static_cast<int>(std::lround(mode->refresh_rate));
			if (hz > 1)
			{
				info.nominal_refresh_hz = hz;
			}
		}
		const float scale = SDL_GetWindowDisplayScale(this->impl_->window);
		if (std::isfinite(scale) && scale > 0.0f)
		{
			info.content_scale = scale;
		}
		return info;
	}

	int Window::exit_code() const
	{
		return this->impl_->exit_code;
	}

	void Window::pump_until_quit()
	{
		while (!this->impl_->closed && !this->impl_->failure)
		{
			SDL_Event event = {};
			if (SDL_PollEvent(&event))
			{
				try
				{
					this->impl_->dispatch_event(event);
				}
				catch (...)
				{
					this->impl_->failure = std::current_exception();
					this->impl_->destroy_window();
					break;
				}
			}
			else
			{
				std::chrono::nanoseconds wait = std::chrono::nanoseconds::zero();
				try
				{
					if (this->impl_->notify != nullptr)
					{
						if (this->impl_->minimized)
						{
							wait = this->impl_->notify->tick_minimized();
						}
						else
						{
							this->impl_->notify->tick();
						}
					}
				}
				catch (...)
				{
					if (this->impl_->failure)
					{
						std::rethrow_exception(this->impl_->failure);
					}
					throw;
				}

				if (this->impl_->minimized && !this->impl_->closed &&
					!this->impl_->failure)
				{
					const int timeout = wait_milliseconds(wait);
					if (timeout > 0)
					{
						SDL_Event woke = {};
						if (SDL_WaitEventTimeout(&woke, timeout))
						{
							try
							{
								this->impl_->dispatch_event(woke);
							}
							catch (...)
							{
								this->impl_->failure = std::current_exception();
								this->impl_->destroy_window();
								break;
							}
						}
					}
				}
			}
		}

		if (this->impl_->failure)
		{
			std::rethrow_exception(this->impl_->failure);
		}
	}

	void Window::close()
	{
		this->impl_->close_window();
	}

	void Window::set_title(const std::wstring& title)
	{
		if (this->impl_->closed || this->impl_->window == nullptr)
		{
			return;
		}
		const std::string utf8 = utf8_from_wide(title);
		if (!SDL_SetWindowTitle(this->impl_->window, utf8.c_str()))
		{
			throw std::runtime_error(
				std::string("SDL_SetWindowTitle failed: ") + SDL_GetError());
		}
	}

	void Window::resize_client(const Vector2I& client_size)
	{
		if (this->impl_->closed || this->impl_->window == nullptr)
		{
			return;
		}
		this->impl_->requested_client_size = client_size;
		const Vector2I logical_size = this->impl_->logical_size_for_pixels(
			client_size.x, client_size.y);
		static_cast<void>(SDL_SetWindowSize(this->impl_->window,
			logical_size.x, logical_size.y));
		static_cast<void>(SDL_SyncWindow(this->impl_->window));
		this->impl_->apply_cursor_confinement();
		this->impl_->report_pixel_size_guarded(true);
	}

	void Window::enter_fullscreen()
	{
		if (this->impl_->closed || this->impl_->window == nullptr)
		{
			return;
		}
		if (!this->impl_->shown)
		{
			this->impl_->fullscreen = true;
			static_cast<void>(SDL_SetWindowBordered(this->impl_->window, false));
			this->impl_->size_to_monitor_bounds();
			static_cast<void>(SDL_SyncWindow(this->impl_->window));
			this->impl_->report_pixel_size_guarded(true);
			return;
		}
		if (!SDL_SetWindowFullscreen(this->impl_->window, true))
		{
			throw std::runtime_error(
				std::string("SDL_SetWindowFullscreen failed: ") +
				SDL_GetError());
		}
		static_cast<void>(SDL_SyncWindow(this->impl_->window));
		this->impl_->fullscreen = true;
		this->impl_->apply_cursor_confinement();
		this->impl_->report_pixel_size_guarded(false);
	}

	void Window::leave_fullscreen(const Vector2I& client_size)
	{
		if (this->impl_->closed || this->impl_->window == nullptr)
		{
			return;
		}
		if (!SDL_SetWindowFullscreen(this->impl_->window, false))
		{
			throw std::runtime_error(
				std::string("SDL_SetWindowFullscreen failed: ") +
				SDL_GetError());
		}
		static_cast<void>(SDL_SetWindowBordered(this->impl_->window, true));
		static_cast<void>(SDL_SyncWindow(this->impl_->window));
		this->impl_->fullscreen = false;
		this->resize_client(client_size);
		this->impl_->apply_cursor_confinement();
	}

	void Window::set_cursor_visible(bool visible)
	{
		if (this->impl_->closed || this->impl_->window == nullptr)
		{
			return;
		}
		this->impl_->cursor.set_visible(this->impl_->window, visible);
	}

	void Window::set_cursor_shape(std::optional<CursorShape> shape)
	{
		if (this->impl_->closed || this->impl_->window == nullptr)
		{
			return;
		}
		Window::validate_cursor_shape(shape);
		this->impl_->cursor.set_shape(this->impl_->window, shape);
	}

	std::optional<CursorShape> Window::cursor_shape() const
	{
		return this->impl_->cursor.shape();
	}

	void Window::set_cursor_confined(bool confined)
	{
		if (this->impl_->closed || this->impl_->window == nullptr)
		{
			return;
		}
		this->impl_->cursor.set_confined(this->impl_->window, confined,
			this->impl_->focused, this->impl_->shown, this->impl_->minimized);
	}

	void Window::refresh_key_labels()
	{
		if (this->impl_->closed || this->impl_->window == nullptr ||
			this->impl_->notify == nullptr || !this->impl_->key_labels_dirty)
		{
			return;
		}
		this->impl_->key_labels_dirty = false;
		this->impl_->notify->on_key_labels_invalidated();
		if (this->impl_->closed || this->impl_->window == nullptr)
		{
			return;
		}
		for (std::size_t index = 1u;
			index < static_cast<std::size_t>(Key::count); ++index)
		{
			if (this->impl_->closed || this->impl_->window == nullptr)
			{
				return;
			}
			const Key key = static_cast<Key>(index);
			const SDL_Scancode scancode = sdl_scancode_from_key(key);
			if (scancode == SDL_SCANCODE_UNKNOWN)
			{
				continue;
			}
			const SDL_Keycode keycode = SDL_GetKeyFromScancode(
				scancode, SDL_KMOD_NONE, false);
			if (keycode == SDLK_UNKNOWN)
			{
				continue;
			}
			const char* name = SDL_GetKeyName(keycode);
			if (name == nullptr)
			{
				continue;
			}
			const std::string_view label(name);
			if (is_valid_key_label(label))
			{
				this->impl_->notify->on_key_label(key, label);
			}
		}
	}

	void Window::prepare_frame()
	{
	}

	void Window::frame_completed()
	{
		if (this->impl_->closed || this->impl_->window == nullptr ||
			!this->impl_->visible || !this->impl_->defer_show ||
			this->impl_->shown)
		{
			return;
		}
		if (this->impl_->fullscreen)
		{
			if (!SDL_SetWindowFullscreen(this->impl_->window, true))
			{
				this->impl_->fullscreen = false;
				static_cast<void>(SDL_SetWindowBordered(this->impl_->window, true));
				const Vector2I logical_size =
					this->impl_->logical_size_for_pixels(
						this->impl_->requested_client_size.x,
						this->impl_->requested_client_size.y);
				static_cast<void>(SDL_SetWindowSize(this->impl_->window,
					logical_size.x, logical_size.y));
				static_cast<void>(SDL_SyncWindow(this->impl_->window));
				if (this->impl_->notify != nullptr)
				{
					try
					{
						this->impl_->notify->on_fullscreen_changed(false);
					}
					catch (...)
					{
						this->impl_->failure = std::current_exception();
						this->impl_->destroy_window();
						throw;
					}
				}
			}
			else
			{
				static_cast<void>(SDL_SyncWindow(this->impl_->window));
			}
		}
		if (this->impl_->closed || this->impl_->window == nullptr)
		{
			return;
		}
		static_cast<void>(SDL_ShowWindow(this->impl_->window));
		this->impl_->shown = true;
		this->impl_->apply_cursor_confinement();
		this->impl_->report_pixel_size_guarded(false);
	}
}
