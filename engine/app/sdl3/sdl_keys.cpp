#include "engine/app/sdl3/sdl_keys.h"
#include "engine/render/text_encoding.h"

#include <array>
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

	SDL_Scancode sdl_scancode_from_key(Key key) noexcept
	{
		switch (key)
		{
		case Key::a: return SDL_SCANCODE_A;
		case Key::b: return SDL_SCANCODE_B;
		case Key::c: return SDL_SCANCODE_C;
		case Key::d: return SDL_SCANCODE_D;
		case Key::e: return SDL_SCANCODE_E;
		case Key::f: return SDL_SCANCODE_F;
		case Key::g: return SDL_SCANCODE_G;
		case Key::h: return SDL_SCANCODE_H;
		case Key::i: return SDL_SCANCODE_I;
		case Key::j: return SDL_SCANCODE_J;
		case Key::k: return SDL_SCANCODE_K;
		case Key::l: return SDL_SCANCODE_L;
		case Key::m: return SDL_SCANCODE_M;
		case Key::n: return SDL_SCANCODE_N;
		case Key::o: return SDL_SCANCODE_O;
		case Key::p: return SDL_SCANCODE_P;
		case Key::q: return SDL_SCANCODE_Q;
		case Key::r: return SDL_SCANCODE_R;
		case Key::s: return SDL_SCANCODE_S;
		case Key::t: return SDL_SCANCODE_T;
		case Key::u: return SDL_SCANCODE_U;
		case Key::v: return SDL_SCANCODE_V;
		case Key::w: return SDL_SCANCODE_W;
		case Key::x: return SDL_SCANCODE_X;
		case Key::y: return SDL_SCANCODE_Y;
		case Key::z: return SDL_SCANCODE_Z;
		case Key::digit_0: return SDL_SCANCODE_0;
		case Key::digit_1: return SDL_SCANCODE_1;
		case Key::digit_2: return SDL_SCANCODE_2;
		case Key::digit_3: return SDL_SCANCODE_3;
		case Key::digit_4: return SDL_SCANCODE_4;
		case Key::digit_5: return SDL_SCANCODE_5;
		case Key::digit_6: return SDL_SCANCODE_6;
		case Key::digit_7: return SDL_SCANCODE_7;
		case Key::digit_8: return SDL_SCANCODE_8;
		case Key::digit_9: return SDL_SCANCODE_9;
		case Key::f1: return SDL_SCANCODE_F1;
		case Key::f2: return SDL_SCANCODE_F2;
		case Key::f3: return SDL_SCANCODE_F3;
		case Key::f4: return SDL_SCANCODE_F4;
		case Key::f5: return SDL_SCANCODE_F5;
		case Key::f6: return SDL_SCANCODE_F6;
		case Key::f7: return SDL_SCANCODE_F7;
		case Key::f8: return SDL_SCANCODE_F8;
		case Key::f9: return SDL_SCANCODE_F9;
		case Key::f10: return SDL_SCANCODE_F10;
		case Key::f11: return SDL_SCANCODE_F11;
		case Key::f12: return SDL_SCANCODE_F12;
		case Key::escape: return SDL_SCANCODE_ESCAPE;
		case Key::tab: return SDL_SCANCODE_TAB;
		case Key::caps_lock: return SDL_SCANCODE_CAPSLOCK;
		case Key::shift: return SDL_SCANCODE_LSHIFT;
		case Key::control: return SDL_SCANCODE_LCTRL;
		case Key::alt: return SDL_SCANCODE_LALT;
		case Key::space: return SDL_SCANCODE_SPACE;
		case Key::enter: return SDL_SCANCODE_RETURN;
		case Key::backspace: return SDL_SCANCODE_BACKSPACE;
		case Key::insert: return SDL_SCANCODE_INSERT;
		case Key::del: return SDL_SCANCODE_DELETE;
		case Key::home: return SDL_SCANCODE_HOME;
		case Key::end: return SDL_SCANCODE_END;
		case Key::page_up: return SDL_SCANCODE_PAGEUP;
		case Key::page_down: return SDL_SCANCODE_PAGEDOWN;
		case Key::left: return SDL_SCANCODE_LEFT;
		case Key::right: return SDL_SCANCODE_RIGHT;
		case Key::up: return SDL_SCANCODE_UP;
		case Key::down: return SDL_SCANCODE_DOWN;
		case Key::print_screen: return SDL_SCANCODE_PRINTSCREEN;
		case Key::scroll_lock: return SDL_SCANCODE_SCROLLLOCK;
		case Key::pause: return SDL_SCANCODE_PAUSE;
		case Key::num_lock: return SDL_SCANCODE_NUMLOCKCLEAR;
		case Key::minus: return SDL_SCANCODE_MINUS;
		case Key::equals: return SDL_SCANCODE_EQUALS;
		case Key::left_bracket: return SDL_SCANCODE_LEFTBRACKET;
		case Key::right_bracket: return SDL_SCANCODE_RIGHTBRACKET;
		case Key::backslash: return SDL_SCANCODE_BACKSLASH;
		case Key::semicolon: return SDL_SCANCODE_SEMICOLON;
		case Key::apostrophe: return SDL_SCANCODE_APOSTROPHE;
		case Key::grave: return SDL_SCANCODE_GRAVE;
		case Key::comma: return SDL_SCANCODE_COMMA;
		case Key::period: return SDL_SCANCODE_PERIOD;
		case Key::slash: return SDL_SCANCODE_SLASH;
		case Key::numpad_0: return SDL_SCANCODE_KP_0;
		case Key::numpad_1: return SDL_SCANCODE_KP_1;
		case Key::numpad_2: return SDL_SCANCODE_KP_2;
		case Key::numpad_3: return SDL_SCANCODE_KP_3;
		case Key::numpad_4: return SDL_SCANCODE_KP_4;
		case Key::numpad_5: return SDL_SCANCODE_KP_5;
		case Key::numpad_6: return SDL_SCANCODE_KP_6;
		case Key::numpad_7: return SDL_SCANCODE_KP_7;
		case Key::numpad_8: return SDL_SCANCODE_KP_8;
		case Key::numpad_9: return SDL_SCANCODE_KP_9;
		case Key::numpad_add: return SDL_SCANCODE_KP_PLUS;
		case Key::numpad_subtract: return SDL_SCANCODE_KP_MINUS;
		case Key::numpad_multiply: return SDL_SCANCODE_KP_MULTIPLY;
		case Key::numpad_divide: return SDL_SCANCODE_KP_DIVIDE;
		case Key::numpad_decimal: return SDL_SCANCODE_KP_PERIOD;
		case Key::international_backslash: return SDL_SCANCODE_NONUSBACKSLASH;
		default: return SDL_SCANCODE_UNKNOWN;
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
		return narrow(wide);
	}
}
