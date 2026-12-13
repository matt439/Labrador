#include "engine/app/sdl3/sdl_keys.h"
#include "engine/core/utf8.h"

#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace labrador
{
	Key key_from_sdl_scancode(SDL_Scancode scancode) noexcept
	{
		switch (scancode)
		{
		case SDL_SCANCODE_A: return Key::a;
		case SDL_SCANCODE_B: return Key::b;
		case SDL_SCANCODE_C: return Key::c;
		case SDL_SCANCODE_D: return Key::d;
		case SDL_SCANCODE_E: return Key::e;
		case SDL_SCANCODE_F: return Key::f;
		case SDL_SCANCODE_G: return Key::g;
		case SDL_SCANCODE_H: return Key::h;
		case SDL_SCANCODE_I: return Key::i;
		case SDL_SCANCODE_J: return Key::j;
		case SDL_SCANCODE_K: return Key::k;
		case SDL_SCANCODE_L: return Key::l;
		case SDL_SCANCODE_M: return Key::m;
		case SDL_SCANCODE_N: return Key::n;
		case SDL_SCANCODE_O: return Key::o;
		case SDL_SCANCODE_P: return Key::p;
		case SDL_SCANCODE_Q: return Key::q;
		case SDL_SCANCODE_R: return Key::r;
		case SDL_SCANCODE_S: return Key::s;
		case SDL_SCANCODE_T: return Key::t;
		case SDL_SCANCODE_U: return Key::u;
		case SDL_SCANCODE_V: return Key::v;
		case SDL_SCANCODE_W: return Key::w;
		case SDL_SCANCODE_X: return Key::x;
		case SDL_SCANCODE_Y: return Key::y;
		case SDL_SCANCODE_Z: return Key::z;

		case SDL_SCANCODE_0: return Key::digit_0;
		case SDL_SCANCODE_1: return Key::digit_1;
		case SDL_SCANCODE_2: return Key::digit_2;
		case SDL_SCANCODE_3: return Key::digit_3;
		case SDL_SCANCODE_4: return Key::digit_4;
		case SDL_SCANCODE_5: return Key::digit_5;
		case SDL_SCANCODE_6: return Key::digit_6;
		case SDL_SCANCODE_7: return Key::digit_7;
		case SDL_SCANCODE_8: return Key::digit_8;
		case SDL_SCANCODE_9: return Key::digit_9;

		case SDL_SCANCODE_F1: return Key::f1;
		case SDL_SCANCODE_F2: return Key::f2;
		case SDL_SCANCODE_F3: return Key::f3;
		case SDL_SCANCODE_F4: return Key::f4;
		case SDL_SCANCODE_F5: return Key::f5;
		case SDL_SCANCODE_F6: return Key::f6;
		case SDL_SCANCODE_F7: return Key::f7;
		case SDL_SCANCODE_F8: return Key::f8;
		case SDL_SCANCODE_F9: return Key::f9;
		case SDL_SCANCODE_F10: return Key::f10;
		case SDL_SCANCODE_F11: return Key::f11;
		case SDL_SCANCODE_F12: return Key::f12;

		case SDL_SCANCODE_ESCAPE: return Key::escape;
		case SDL_SCANCODE_TAB: return Key::tab;
		case SDL_SCANCODE_CAPSLOCK: return Key::caps_lock;
		case SDL_SCANCODE_LSHIFT:
		case SDL_SCANCODE_RSHIFT: return Key::shift;
		case SDL_SCANCODE_LCTRL:
		case SDL_SCANCODE_RCTRL: return Key::control;
		case SDL_SCANCODE_LALT:
		case SDL_SCANCODE_RALT: return Key::alt;
		case SDL_SCANCODE_SPACE: return Key::space;
		case SDL_SCANCODE_RETURN:
		case SDL_SCANCODE_KP_ENTER: return Key::enter;
		case SDL_SCANCODE_BACKSPACE: return Key::backspace;

		case SDL_SCANCODE_INSERT: return Key::insert;
		case SDL_SCANCODE_DELETE: return Key::del;
		case SDL_SCANCODE_HOME: return Key::home;
		case SDL_SCANCODE_END: return Key::end;
		case SDL_SCANCODE_PAGEUP: return Key::page_up;
		case SDL_SCANCODE_PAGEDOWN: return Key::page_down;

		case SDL_SCANCODE_LEFT: return Key::left;
		case SDL_SCANCODE_RIGHT: return Key::right;
		case SDL_SCANCODE_UP: return Key::up;
		case SDL_SCANCODE_DOWN: return Key::down;

		case SDL_SCANCODE_PRINTSCREEN: return Key::print_screen;
		case SDL_SCANCODE_SCROLLLOCK: return Key::scroll_lock;
		case SDL_SCANCODE_PAUSE: return Key::pause;
		case SDL_SCANCODE_NUMLOCKCLEAR: return Key::num_lock;

		case SDL_SCANCODE_MINUS: return Key::minus;
		case SDL_SCANCODE_EQUALS: return Key::equals;
		case SDL_SCANCODE_LEFTBRACKET: return Key::left_bracket;
		case SDL_SCANCODE_RIGHTBRACKET: return Key::right_bracket;
		case SDL_SCANCODE_BACKSLASH: return Key::backslash;
		case SDL_SCANCODE_SEMICOLON: return Key::semicolon;
		case SDL_SCANCODE_APOSTROPHE: return Key::apostrophe;
		case SDL_SCANCODE_GRAVE: return Key::grave;
		case SDL_SCANCODE_COMMA: return Key::comma;
		case SDL_SCANCODE_PERIOD: return Key::period;
		case SDL_SCANCODE_SLASH: return Key::slash;

		case SDL_SCANCODE_KP_0: return Key::numpad_0;
		case SDL_SCANCODE_KP_1: return Key::numpad_1;
		case SDL_SCANCODE_KP_2: return Key::numpad_2;
		case SDL_SCANCODE_KP_3: return Key::numpad_3;
		case SDL_SCANCODE_KP_4: return Key::numpad_4;
		case SDL_SCANCODE_KP_5: return Key::numpad_5;
		case SDL_SCANCODE_KP_6: return Key::numpad_6;
		case SDL_SCANCODE_KP_7: return Key::numpad_7;
		case SDL_SCANCODE_KP_8: return Key::numpad_8;
		case SDL_SCANCODE_KP_9: return Key::numpad_9;
		case SDL_SCANCODE_KP_PLUS: return Key::numpad_add;
		case SDL_SCANCODE_KP_MINUS: return Key::numpad_subtract;
		case SDL_SCANCODE_KP_MULTIPLY: return Key::numpad_multiply;
		case SDL_SCANCODE_KP_DIVIDE: return Key::numpad_divide;
		case SDL_SCANCODE_KP_PERIOD: return Key::numpad_decimal;

		case SDL_SCANCODE_NONUSBACKSLASH: return Key::international_backslash;

		default: return Key::none;
		}
	}

	bool is_right_sdl_modifier(SDL_Scancode scancode) noexcept
	{
		return scancode == SDL_SCANCODE_RSHIFT ||
			scancode == SDL_SCANCODE_RCTRL ||
			scancode == SDL_SCANCODE_RALT;
	}

	std::optional<MouseButton> mouse_button_from_sdl(Uint8 button) noexcept
	{
		switch (button)
		{
		case SDL_BUTTON_LEFT: return MouseButton::left;
		case SDL_BUTTON_RIGHT: return MouseButton::right;
		case SDL_BUTTON_MIDDLE: return MouseButton::middle;
		case SDL_BUTTON_X1: return MouseButton::x1;
		case SDL_BUTTON_X2: return MouseButton::x2;
		default: return std::nullopt;
		}
	}

	SDL_SystemCursor sdl_cursor_for(CursorShape shape) noexcept
	{
		switch (shape)
		{
		case CursorShape::arrow: return SDL_SYSTEM_CURSOR_DEFAULT;
		case CursorShape::hand: return SDL_SYSTEM_CURSOR_POINTER;
		case CursorShape::text: return SDL_SYSTEM_CURSOR_TEXT;
		case CursorShape::crosshair: return SDL_SYSTEM_CURSOR_CROSSHAIR;
		case CursorShape::move: return SDL_SYSTEM_CURSOR_MOVE;
		case CursorShape::not_allowed: return SDL_SYSTEM_CURSOR_NOT_ALLOWED;
		default: return SDL_SYSTEM_CURSOR_DEFAULT;
		}
	}

	std::string utf8_from_wide(std::wstring_view wide)
	{
		if (wide.find(L'\0') != std::wstring_view::npos)
		{
			throw std::invalid_argument(
				"Window title must not contain an embedded NUL character.");
		}

		std::string utf8;
		utf8.reserve(wide.size());
		if constexpr (sizeof(wchar_t) == 2u)
		{
			for (std::size_t i = 0u; i < wide.size(); ++i)
			{
				const std::uint16_t unit = static_cast<std::uint16_t>(wide[i]);
				if (unit >= 0xD800u && unit <= 0xDBFFu && i + 1u < wide.size())
				{
					const std::uint16_t low =
						static_cast<std::uint16_t>(wide[i + 1u]);
					if (low >= 0xDC00u && low <= 0xDFFFu)
					{
						const char32_t cp = 0x10000u +
							((static_cast<char32_t>(unit - 0xD800u) << 10u) |
								static_cast<char32_t>(low - 0xDC00u));
						append_utf8(utf8, cp);
						++i;
						continue;
					}
				}
				append_utf8(utf8, static_cast<char32_t>(unit));
			}
		}
		else
		{
			for (const wchar_t ch : wide)
			{
				append_utf8(utf8, static_cast<char32_t>(ch));
			}
		}
		return utf8;
	}
}
