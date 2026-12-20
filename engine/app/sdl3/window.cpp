#include "engine/app/window.h"
#include "engine/app/modifier_sides.h"
#include "engine/app/sdl3/sdl_keys.h"
#include "engine/core/utf8.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_touch.h>
#include <SDL3/SDL_video.h>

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
#include <vector>

namespace labrador
{
	namespace
	{
		struct SdlVideoSubsystem
		{
			bool initialized = false;

			SdlVideoSubsystem()
			{
				static_cast<void>(SDL_SetHint(
					SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0"));
				static_cast<void>(SDL_SetHint(
					SDL_HINT_TOUCH_MOUSE_EVENTS, "0"));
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

		struct ActiveTouch
		{
			SDL_TouchID touch_id = 0u;
			SDL_FingerID finger_id = 0u;
			std::uint32_t point = 0u;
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
				const char32_t point = next_utf8_code_point(label, index);
				if (point < 0x20u || (point >= 0x7fu && point <= 0x9fu) ||
					point == 0x2028u || point == 0x2029u)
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
		SDL_Cursor* active_cursor = nullptr;
		WindowNotify* notify = nullptr;

		bool visible = true;
		bool defer_show = false;
		bool shown = false;
		bool fullscreen = false;
		bool minimized = false;
		bool focused = false;
		bool cursor_visible = true;
		bool cursor_confined = false;
		std::optional<CursorShape> cursor_shape;

		bool closed = false;
		bool close_guard = false;
		int exit_code = 0;
		int held_buttons = 0;
		int last_pixel_width = 0;
		int last_pixel_height = 0;
		std::exception_ptr failure;
		ModifierSides modifiers;
		bool key_labels_dirty = true;
		std::vector<ActiveTouch> active_touches;
		std::uint32_t next_touch_point = 1u;

		~Impl()
		{
			this->destroy_window();
		}

		void destroy_window()
		{
			if (this->held_buttons > 0)
			{
				this->held_buttons = 0;
				static_cast<void>(SDL_CaptureMouse(false));
			}
			if (this->active_cursor != nullptr)
			{
				SDL_Cursor* default_cursor = SDL_GetDefaultCursor();
				if (default_cursor != nullptr)
				{
					static_cast<void>(SDL_SetCursor(default_cursor));
				}
				SDL_DestroyCursor(this->active_cursor);
				this->active_cursor = nullptr;
			}
			if (!this->cursor_visible)
			{
				static_cast<void>(SDL_ShowCursor());
				this->cursor_visible = true;
			}
			if (this->window != nullptr)
			{
				static_cast<void>(SDL_SetWindowMouseRect(this->window, nullptr));
				static_cast<void>(SDL_StopTextInput(this->window));
				SDL_DestroyWindow(this->window);
				this->window = nullptr;
			}
			SDL_FlushEvents(SDL_EVENT_WINDOW_FIRST, SDL_EVENT_WINDOW_LAST);
			SDL_FlushEvent(SDL_EVENT_QUIT);
			this->window_id = 0u;
			this->active_touches.clear();
			this->closed = true;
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

		std::uint32_t find_or_add_touch(SDL_TouchID touch_id,
			SDL_FingerID finger_id)
		{
			for (const ActiveTouch& active : this->active_touches)
			{
				if (active.touch_id == touch_id &&
					active.finger_id == finger_id)
				{
					return active.point;
				}
			}
			std::uint32_t candidate = this->next_touch_point;
			if (candidate == 0u)
			{
				candidate = 1u;
			}
			while (true)
			{
				bool used = false;
				for (const ActiveTouch& active : this->active_touches)
				{
					if (active.point == candidate)
					{
						used = true;
						break;
					}
				}
				if (!used)
				{
					break;
				}
				++candidate;
				if (candidate == 0u)
				{
					candidate = 1u;
				}
			}
			this->next_touch_point = candidate + 1u;
			if (this->next_touch_point == 0u)
			{
				this->next_touch_point = 1u;
			}
			this->active_touches.push_back(ActiveTouch{
				touch_id, finger_id, candidate });
			return candidate;
		}

		std::optional<std::uint32_t> take_touch(SDL_TouchID touch_id,
			SDL_FingerID finger_id)
		{
			for (std::size_t index = 0u; index < this->active_touches.size();
				++index)
			{
				if (this->active_touches[index].touch_id == touch_id &&
					this->active_touches[index].finger_id == finger_id)
				{
					const std::uint32_t point = this->active_touches[index].point;
					this->active_touches.erase(
						this->active_touches.begin() +
						static_cast<std::ptrdiff_t>(index));
					return point;
				}
			}
			return std::nullopt;
		}

		std::optional<std::uint32_t> find_touch(SDL_TouchID touch_id,
			SDL_FingerID finger_id) const
		{
			for (const ActiveTouch& active : this->active_touches)
			{
				if (active.touch_id == touch_id &&
					active.finger_id == finger_id)
				{
					return active.point;
				}
			}
			return std::nullopt;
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
				return;
			}
			SDL_Rect bounds = {};
			if (!SDL_GetDisplayBounds(display_id, &bounds) ||
				bounds.w <= 0 || bounds.h <= 0)
			{
				return;
			}
			static_cast<void>(SDL_SetWindowPosition(
				this->window, bounds.x, bounds.y));
			static_cast<void>(SDL_SetWindowSize(
				this->window, bounds.w, bounds.h));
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
			this->apply_cursor_confinement();
			this->notify->on_resuming();
		}

		void apply_cursor_visibility() const
		{
			if (this->window == nullptr)
			{
				return;
			}
			if (this->cursor_visible)
			{
				static_cast<void>(SDL_ShowCursor());
			}
			else
			{
				static_cast<void>(SDL_HideCursor());
			}
		}

		void apply_cursor_shape(std::optional<CursorShape> shape)
		{
			if (this->window == nullptr)
			{
				return;
			}
			const SDL_SystemCursor system_cursor = shape.has_value()
				? sdl_cursor_for(*shape)
				: SDL_SYSTEM_CURSOR_DEFAULT;
			SDL_Cursor* next = SDL_CreateSystemCursor(system_cursor);
			if (next == nullptr)
			{
				throw std::runtime_error(
					std::string("SDL_CreateSystemCursor failed: ") +
					SDL_GetError());
			}
			static_cast<void>(SDL_SetCursor(next));
			if (this->active_cursor != nullptr)
			{
				SDL_DestroyCursor(this->active_cursor);
			}
			this->active_cursor = next;
			this->cursor_shape = shape;
		}

		void apply_cursor_confinement() const
		{
			if (this->window == nullptr)
			{
				return;
			}
			if (this->cursor_confined && this->focused && this->shown &&
				!this->minimized)
			{
				int width = 0;
				int height = 0;
				SDL_GetWindowSize(this->window, &width, &height);
				if (width > 0 && height > 0)
				{
					const SDL_Rect rect = { 0, 0, width, height };
					static_cast<void>(SDL_SetWindowMouseRect(this->window, &rect));
					return;
				}
			}
			static_cast<void>(SDL_SetWindowMouseRect(this->window, nullptr));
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
				if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
					event.window.windowID != this->window_id)
				{
					return;
				}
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
						this->destroy_window();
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
					if (this->held_buttons > 0)
					{
						this->held_buttons = 0;
						static_cast<void>(SDL_CaptureMouse(false));
						this->notify->on_mouse_capture_lost();
						if (this->closed)
						{
							return;
						}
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
				if (this->held_buttons > 0)
				{
					this->held_buttons = 0;
					static_cast<void>(SDL_CaptureMouse(false));
					this->notify->on_mouse_capture_lost();
					if (this->closed)
					{
						return;
					}
				}
				this->apply_cursor_confinement();
				this->notify->on_deactivated();
				return;

			case SDL_EVENT_KEYMAP_CHANGED:
				this->key_labels_dirty = true;
				return;

			case SDL_EVENT_KEY_DOWN:
			case SDL_EVENT_KEY_UP:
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
				return;
			}

			case SDL_EVENT_TEXT_INPUT:
			{
				if (event.text.windowID != this->window_id ||
					event.text.text == nullptr)
				{
					return;
				}
				const std::string_view text(event.text.text);
				std::size_t index = 0u;
				while (index < text.size())
				{
					const char32_t code_point = next_utf8_code_point(text, index);
					this->notify->on_text(code_point);
				}
				return;
			}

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

			case SDL_EVENT_FINGER_DOWN:
			case SDL_EVENT_FINGER_MOTION:
			case SDL_EVENT_FINGER_UP:
			case SDL_EVENT_FINGER_CANCELED:
			{
				if (event.tfinger.windowID != this->window_id ||
					event.tfinger.touchID == SDL_MOUSE_TOUCHID ||
					SDL_GetTouchDeviceType(event.tfinger.touchID) !=
						SDL_TOUCH_DEVICE_DIRECT)
				{
					return;
				}
				if (event.type == SDL_EVENT_FINGER_CANCELED)
				{
					const std::optional<std::uint32_t> point =
						this->take_touch(event.tfinger.touchID,
							event.tfinger.fingerID);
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
					const std::uint32_t point = this->find_or_add_touch(
						event.tfinger.touchID, event.tfinger.fingerID);
					this->notify->on_touch_down(point, pixel_x, pixel_y);
				}
				else if (event.type == SDL_EVENT_FINGER_MOTION)
				{
					const std::optional<std::uint32_t> point =
						this->find_touch(event.tfinger.touchID,
							event.tfinger.fingerID);
					if (point.has_value())
					{
						this->notify->on_touch_move(*point, pixel_x, pixel_y);
					}
				}
				else
				{
					const std::optional<std::uint32_t> point =
						this->take_touch(event.tfinger.touchID,
							event.tfinger.fingerID);
					if (point.has_value())
					{
						this->notify->on_touch_up(*point, pixel_x, pixel_y);
					}
				}
				return;
			}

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
		this->impl_->cursor_visible = options.cursor_visible;
		this->impl_->cursor_confined = options.cursor_confined;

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
		this->impl_->window = SDL_CreateWindow(title.c_str(), width, height, flags);
		if (this->impl_->window == nullptr)
		{
			throw std::runtime_error(
				std::string("SDL_CreateWindow failed: ") + SDL_GetError());
		}

		this->impl_->window_id = SDL_GetWindowID(this->impl_->window);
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
		}
		this->impl_->apply_cursor_shape(options.cursor_shape);
		this->impl_->apply_cursor_visibility();
		static_cast<void>(SDL_StartTextInput(this->impl_->window));

		if (options.fullscreen)
		{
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
				}
				else
				{
					static_cast<void>(SDL_SyncWindow(this->impl_->window));
				}
			}
			static_cast<void>(SDL_ShowWindow(this->impl_->window));
			this->impl_->shown = true;
			this->impl_->apply_cursor_confinement();
			this->impl_->report_pixel_size(true);
		}
		else if (options.visible && defer_show)
		{
			this->impl_->report_pixel_size(true);
		}
	}

	Window::~Window() = default;

	void* Window::handle() const
	{
		return this->impl_->window;
	}

	WindowDisplayInfo Window::display_info() const
	{
		WindowDisplayInfo info;
		if (this->impl_->window == nullptr)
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

	void Window::close() const
	{
		this->impl_->destroy_window();
	}

	void Window::set_title(const std::wstring& title) const
	{
		if (this->impl_->window == nullptr)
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

	void Window::resize_client(const Vector2I& client_size) const
	{
		if (this->impl_->window == nullptr)
		{
			return;
		}
		const Vector2I logical_size = this->impl_->logical_size_for_pixels(
			client_size.x, client_size.y);
		static_cast<void>(SDL_SetWindowSize(this->impl_->window,
			logical_size.x, logical_size.y));
		static_cast<void>(SDL_SyncWindow(this->impl_->window));
		this->impl_->apply_cursor_confinement();
		try
		{
			this->impl_->report_pixel_size(true);
		}
		catch (...)
		{
			this->impl_->failure = std::current_exception();
			this->impl_->destroy_window();
			throw;
		}
	}

	void Window::enter_fullscreen() const
	{
		if (this->impl_->window == nullptr)
		{
			return;
		}
		if (!this->impl_->shown)
		{
			this->impl_->fullscreen = true;
			this->impl_->size_to_monitor_bounds();
			static_cast<void>(SDL_SyncWindow(this->impl_->window));
			this->impl_->report_pixel_size(true);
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
		this->impl_->report_pixel_size(false);
	}

	void Window::leave_fullscreen(const Vector2I& client_size) const
	{
		if (this->impl_->window == nullptr)
		{
			return;
		}
		if (!SDL_SetWindowFullscreen(this->impl_->window, false))
		{
			throw std::runtime_error(
				std::string("SDL_SetWindowFullscreen failed: ") +
				SDL_GetError());
		}
		static_cast<void>(SDL_SyncWindow(this->impl_->window));
		this->impl_->fullscreen = false;
		this->resize_client(client_size);
		this->impl_->apply_cursor_confinement();
	}

	void Window::set_cursor_visible(bool visible) const
	{
		if (this->impl_->window == nullptr)
		{
			return;
		}
		this->impl_->cursor_visible = visible;
		this->impl_->apply_cursor_visibility();
	}

	void Window::set_cursor_shape(std::optional<CursorShape> shape) const
	{
		if (this->impl_->window == nullptr)
		{
			return;
		}
		Window::validate_cursor_shape(shape);
		this->impl_->apply_cursor_shape(shape);
	}

	std::optional<CursorShape> Window::cursor_shape() const
	{
		return this->impl_->cursor_shape;
	}

	void Window::set_cursor_confined(bool confined) const
	{
		if (this->impl_->window == nullptr)
		{
			return;
		}
		this->impl_->cursor_confined = confined;
		this->impl_->apply_cursor_confinement();
	}

	void Window::refresh_key_labels() const
	{
		if (this->impl_->window == nullptr || this->impl_->notify == nullptr ||
			!this->impl_->key_labels_dirty)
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
		if (this->impl_->window == nullptr || !this->impl_->visible ||
			!this->impl_->defer_show || this->impl_->shown)
		{
			return;
		}
		if (this->impl_->fullscreen)
		{
			if (!SDL_SetWindowFullscreen(this->impl_->window, true))
			{
				this->impl_->fullscreen = false;
			}
			else
			{
				static_cast<void>(SDL_SyncWindow(this->impl_->window));
			}
		}
		static_cast<void>(SDL_ShowWindow(this->impl_->window));
		this->impl_->shown = true;
		this->impl_->apply_cursor_confinement();
		this->impl_->report_pixel_size(false);
	}
}
