#include "engine/app/window.h"
#include "engine/app/modifier_sides.h"
#include "engine/app/sdl3/sdl_keys.h"
#include "engine/core/utf8.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>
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

namespace labrador
{
	namespace
	{
		struct SdlVideoSubsystem
		{
			bool ok = false;

			SdlVideoSubsystem() :
				ok(SDL_InitSubSystem(SDL_INIT_VIDEO))
			{
				if (!this->ok)
				{
					throw std::runtime_error(
						std::string("SDL_InitSubSystem(SDL_INIT_VIDEO) failed: ") +
						SDL_GetError());
				}
			}

			~SdlVideoSubsystem()
			{
				if (this->ok)
				{
					SDL_QuitSubSystem(SDL_INIT_VIDEO);
				}
			}

			SdlVideoSubsystem(const SdlVideoSubsystem&) = delete;
			SdlVideoSubsystem& operator=(const SdlVideoSubsystem&) = delete;
		};

		int wait_milliseconds(std::chrono::nanoseconds wait)
		{
			if (wait <= std::chrono::nanoseconds::zero())
			{
				return 0;
			}
			const std::chrono::milliseconds rounded =
				std::chrono::duration_cast<std::chrono::milliseconds>(wait);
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
		std::exception_ptr failure;
		ModifierSides modifiers;
		bool key_labels_dirty = true;

		~Impl()
		{
			if (this->active_cursor != nullptr)
			{
				SDL_DestroyCursor(this->active_cursor);
				this->active_cursor = nullptr;
			}
			if (this->window != nullptr)
			{
				static_cast<void>(SDL_StopTextInput(this->window));
				SDL_DestroyWindow(this->window);
				this->window = nullptr;
			}
		}

		void destroy_window()
		{
			if (this->window != nullptr)
			{
				static_cast<void>(SDL_SetWindowMouseRect(this->window, nullptr));
				static_cast<void>(SDL_StopTextInput(this->window));
				SDL_DestroyWindow(this->window);
				this->window = nullptr;
			}
			this->window_id = 0u;
			this->closed = true;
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

		void apply_cursor_shape()
		{
			if (this->window == nullptr)
			{
				return;
			}
			SDL_Cursor* next = nullptr;
			if (this->cursor_shape.has_value())
			{
				next = SDL_CreateSystemCursor(sdl_cursor_for(*this->cursor_shape));
			}
			else
			{
				next = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT);
			}
			if (next != nullptr)
			{
				static_cast<void>(SDL_SetCursor(next));
				if (this->active_cursor != nullptr)
				{
					SDL_DestroyCursor(this->active_cursor);
				}
				this->active_cursor = next;
			}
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
				int w = 0;
				int h = 0;
				SDL_GetWindowSize(this->window, &w, &h);
				if (w > 0 && h > 0)
				{
					const SDL_Rect rect = { 0, 0, w, h };
					static_cast<void>(SDL_SetWindowMouseRect(this->window, &rect));
					return;
				}
			}
			static_cast<void>(SDL_SetWindowMouseRect(this->window, nullptr));
		}

		void scale_mouse_to_pixels(float logical_x, float logical_y,
			int& pixel_x, int& pixel_y) const
		{
			int win_w = 0;
			int win_h = 0;
			int pix_w = 0;
			int pix_h = 0;
			SDL_GetWindowSize(this->window, &win_w, &win_h);
			SDL_GetWindowSizeInPixels(this->window, &pix_w, &pix_h);
			const float scale_x = win_w > 0
				? static_cast<float>(pix_w) / static_cast<float>(win_w)
				: 1.0f;
			const float scale_y = win_h > 0
				? static_cast<float>(pix_h) / static_cast<float>(win_h)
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
					int w = 0;
					int h = 0;
					SDL_GetWindowSizeInPixels(this->window, &w, &h);
					if (w > 0 && h > 0)
					{
						this->apply_cursor_confinement();
						this->notify->on_window_size_changed(w, h);
					}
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
				this->minimized = true;
				this->apply_cursor_confinement();
				this->notify->on_suspending();
				return;

			case SDL_EVENT_WINDOW_RESTORED:
				if (event.window.windowID != this->window_id)
				{
					return;
				}
				if (this->minimized)
				{
					this->minimized = false;
					this->apply_cursor_confinement();
					this->notify->on_resuming();
				}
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
					const char32_t cp = next_utf8_code_point(text, index);
					this->notify->on_text(cp);
				}
				return;
			}

			case SDL_EVENT_MOUSE_MOTION:
			{
				if (event.motion.windowID != this->window_id)
				{
					return;
				}
				int px = 0;
				int py = 0;
				this->scale_mouse_to_pixels(event.motion.x, event.motion.y,
					px, py);
				this->notify->on_mouse_move(px, py);
				return;
			}

			case SDL_EVENT_MOUSE_BUTTON_DOWN:
			case SDL_EVENT_MOUSE_BUTTON_UP:
			{
				if (event.button.windowID != this->window_id)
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
					this->notify->on_mouse_button_down(*button);
				}
				else
				{
					this->notify->on_mouse_button_up(*button);
				}
				return;
			}

			case SDL_EVENT_MOUSE_WHEEL:
				if (event.wheel.windowID != this->window_id)
				{
					return;
				}
				if (event.wheel.y != 0.0f)
				{
					this->notify->on_mouse_wheel(event.wheel.y);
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
				if (event.tfinger.windowID != this->window_id)
				{
					return;
				}
				const std::uint32_t point =
					static_cast<std::uint32_t>(event.tfinger.fingerID);
				if (event.type == SDL_EVENT_FINGER_CANCELED)
				{
					this->notify->on_touch_cancel(point);
					return;
				}
				int pix_w = 0;
				int pix_h = 0;
				SDL_GetWindowSizeInPixels(this->window, &pix_w, &pix_h);
				const int px = static_cast<int>(
					std::lround(event.tfinger.x * static_cast<float>(pix_w)));
				const int py = static_cast<int>(
					std::lround(event.tfinger.y * static_cast<float>(pix_h)));
				if (event.type == SDL_EVENT_FINGER_DOWN)
				{
					this->notify->on_touch_down(point, px, py);
				}
				else if (event.type == SDL_EVENT_FINGER_MOTION)
				{
					this->notify->on_touch_move(point, px, py);
				}
				else
				{
					this->notify->on_touch_up(point, px, py);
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
		bool defer_show) :
		impl_(std::make_unique<Impl>())
	{
		Window::validate_cursor_shape(options.cursor_shape);
		const std::string title = utf8_from_wide(options.window_title);

		this->impl_->notify = notify;
		this->impl_->visible = options.visible;
		this->impl_->defer_show = defer_show;
		this->impl_->fullscreen = options.fullscreen;
		this->impl_->cursor_visible = options.cursor_visible;
		this->impl_->cursor_confined = options.cursor_confined;
		this->impl_->cursor_shape = options.cursor_shape;

		SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN;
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
		static_cast<void>(SDL_SetWindowMinimumSize(this->impl_->window,
			options.min_window_width, options.min_window_height));
		this->impl_->apply_cursor_shape();
		this->impl_->apply_cursor_visibility();
		static_cast<void>(SDL_StartTextInput(this->impl_->window));

		if (options.visible && !defer_show)
		{
			if (options.fullscreen)
			{
				static_cast<void>(SDL_SetWindowFullscreen(this->impl_->window, true));
			}
			static_cast<void>(SDL_ShowWindow(this->impl_->window));
			this->impl_->shown = true;
			this->impl_->apply_cursor_confinement();
			if (this->impl_->notify != nullptr)
			{
				int pix_w = 0;
				int pix_h = 0;
				SDL_GetWindowSizeInPixels(this->impl_->window, &pix_w, &pix_h);
				if (pix_w > 0 && pix_h > 0)
				{
					this->impl_->notify->on_window_size_changed(pix_w, pix_h);
				}
			}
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
		static_cast<void>(SDL_SetWindowSize(this->impl_->window,
			client_size.x, client_size.y));
		static_cast<void>(SDL_SyncWindow(this->impl_->window));
		if (this->impl_->notify != nullptr)
		{
			int pix_w = 0;
			int pix_h = 0;
			SDL_GetWindowSizeInPixels(this->impl_->window, &pix_w, &pix_h);
			if (pix_w > 0 && pix_h > 0)
			{
				this->impl_->notify->on_window_size_changed(pix_w, pix_h);
			}
		}
	}

	void Window::enter_fullscreen() const
	{
		if (this->impl_->window == nullptr)
		{
			return;
		}
		this->impl_->fullscreen = true;
		static_cast<void>(SDL_SetWindowFullscreen(this->impl_->window, true));
		this->impl_->apply_cursor_confinement();
	}

	void Window::leave_fullscreen(const Vector2I& client_size) const
	{
		if (this->impl_->window == nullptr)
		{
			return;
		}
		this->impl_->fullscreen = false;
		static_cast<void>(SDL_SetWindowFullscreen(this->impl_->window, false));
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
		Window::validate_cursor_shape(shape);
		if (this->impl_->window == nullptr)
		{
			return;
		}
		this->impl_->cursor_shape = shape;
		this->impl_->apply_cursor_shape();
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
			static_cast<void>(SDL_SetWindowFullscreen(this->impl_->window, true));
		}
		static_cast<void>(SDL_ShowWindow(this->impl_->window));
		this->impl_->shown = true;
		this->impl_->apply_cursor_confinement();
	}
}
