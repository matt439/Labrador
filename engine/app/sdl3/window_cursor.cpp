#include "engine/app/sdl3/window_cursor.h"

#include "engine/app/sdl3/sdl_keys.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_rect.h>

#include <stdexcept>
#include <string>

namespace labrador
{
	SdlWindowCursor::~SdlWindowCursor()
	{
		this->destroy(nullptr);
	}

	void SdlWindowCursor::init(bool visible, bool confined)
	{
		this->visible_ = visible;
		this->confined_ = confined;
	}

	void SdlWindowCursor::destroy(SDL_Window* window)
	{
		const bool owns_cursor = window != nullptr &&
			(SDL_GetMouseFocus() == window ||
				(this->active_cursor_ != nullptr &&
					SDL_GetCursor() == this->active_cursor_));
		// Restore SDL's default cursor before destroying our system cursor so
		// SDL never retains a dangling cursor pointer.
		if (this->active_cursor_ != nullptr)
		{
			if (SDL_GetCursor() == this->active_cursor_)
			{
				SDL_Cursor* default_cursor = SDL_GetDefaultCursor();
				if (default_cursor != nullptr)
				{
					static_cast<void>(SDL_SetCursor(default_cursor));
				}
			}
			SDL_DestroyCursor(this->active_cursor_);
			this->active_cursor_ = nullptr;
		}
		if (!this->visible_)
		{
			if (owns_cursor)
			{
				static_cast<void>(SDL_ShowCursor());
			}
			this->visible_ = true;
		}
		if (window != nullptr)
		{
			static_cast<void>(SDL_SetWindowMouseRect(window, nullptr));
		}
	}

	void SdlWindowCursor::set_visible(SDL_Window* window, bool visible)
	{
		this->visible_ = visible;
		this->apply_visibility(window);
	}

	void SdlWindowCursor::set_shape(SDL_Window* window,
		std::optional<CursorShape> shape)
	{
		if (window == nullptr)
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
		// Install the replacement before freeing the previous cursor so a
		// failed create leaves the old cursor active, without overriding
		// another focused window's cursor.
		if (SDL_GetMouseFocus() == window ||
			(this->active_cursor_ != nullptr &&
				SDL_GetCursor() == this->active_cursor_))
		{
			static_cast<void>(SDL_SetCursor(next));
		}
		if (this->active_cursor_ != nullptr)
		{
			SDL_DestroyCursor(this->active_cursor_);
		}
		this->active_cursor_ = next;
		this->shape_ = shape;
	}

	void SdlWindowCursor::set_confined(SDL_Window* window, bool confined,
		bool focused, bool shown, bool minimized)
	{
		this->confined_ = confined;
		this->apply_confinement(window, focused, shown, minimized);
	}

	void SdlWindowCursor::apply_shape(SDL_Window* window) const
	{
		if (window == nullptr || SDL_GetMouseFocus() != window ||
			this->active_cursor_ == nullptr)
		{
			return;
		}
		static_cast<void>(SDL_SetCursor(this->active_cursor_));
	}

	void SdlWindowCursor::apply_visibility(SDL_Window* window) const
	{
		if (window == nullptr || SDL_GetMouseFocus() != window)
		{
			return;
		}
		if (this->visible_)
		{
			static_cast<void>(SDL_ShowCursor());
		}
		else
		{
			static_cast<void>(SDL_HideCursor());
		}
	}

	void SdlWindowCursor::apply_confinement(SDL_Window* window, bool focused,
		bool shown, bool minimized) const
	{
		if (window == nullptr)
		{
			return;
		}
		// Only confine while focused, visible and unminimized so switching away
		// or minimizing never traps the pointer outside the active window.
		if (this->confined_ && focused && shown && !minimized)
		{
			int width = 0;
			int height = 0;
			SDL_GetWindowSize(window, &width, &height);
			if (width > 0 && height > 0)
			{
				const SDL_Rect rect = { 0, 0, width, height };
				static_cast<void>(SDL_SetWindowMouseRect(window, &rect));
				return;
			}
		}
		static_cast<void>(SDL_SetWindowMouseRect(window, nullptr));
	}
}
