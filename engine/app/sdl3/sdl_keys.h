#pragma once

#include "engine/app/window.h"
#include "engine/input/keyboard.h"
#include "engine/input/mouse.h"

#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL_stdinc.h>

#include <optional>
#include <string>
#include <string_view>

namespace labrador
{
	Key key_from_sdl_scancode(SDL_Scancode scancode) noexcept;
	SDL_Scancode sdl_scancode_from_key(Key key) noexcept;
	bool is_right_sdl_modifier(SDL_Scancode scancode) noexcept;
	std::optional<MouseButton> mouse_button_from_sdl(Uint8 button) noexcept;
	SDL_SystemCursor sdl_cursor_for(CursorShape shape) noexcept;

	// Encodes a wide string to UTF-8, rejecting any embedded NUL with
	// std::invalid_argument rather than silently truncating the title.
	std::string utf8_from_wide(std::wstring_view wide);
}
