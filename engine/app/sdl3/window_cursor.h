#pragma once

#include "engine/app/window.h"

#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_video.h>

#include <optional>

namespace labrador
{
	// Backend-private owner for SDL3 cursor shape, visibility and confinement
	// state. `active_cursor_` is owned by this object and destroyed after
	// restoring SDL's default cursor during teardown.
	class SdlWindowCursor
	{
	public:
		SdlWindowCursor() = default;
		~SdlWindowCursor() = default;

		SdlWindowCursor(const SdlWindowCursor&) = delete;
		SdlWindowCursor& operator=(const SdlWindowCursor&) = delete;

		void init(bool visible, bool confined);
		void destroy(SDL_Window* window);

		bool visible() const noexcept { return this->visible_; }
		bool confined() const noexcept { return this->confined_; }
		std::optional<CursorShape> shape() const noexcept
		{
			return this->shape_;
		}

		void set_visible(SDL_Window* window, bool visible);
		void set_shape(SDL_Window* window, std::optional<CursorShape> shape);
		void set_confined(SDL_Window* window, bool confined, bool focused,
			bool shown, bool minimized);

		void apply_visibility(SDL_Window* window) const;
		void apply_confinement(SDL_Window* window, bool focused, bool shown,
			bool minimized) const;

	private:
		SDL_Cursor* active_cursor_ = nullptr;
		bool visible_ = true;
		bool confined_ = false;
		std::optional<CursorShape> shape_;
	};
}
