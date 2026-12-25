#include <doctest/doctest.h>

#include "engine/app/sdl3/sdl_keys.h"
#include "engine/app/window.h"
#include "engine/math/vector2i.h"

#include <SDL3/SDL_events.h>

#include <stdexcept>
#include <string>

using namespace labrador;

namespace
{
	class ClosingNotify final : public WindowNotify
	{
	public:
		explicit ClosingNotify(Window** window) : window_(window) {}

		void tick() override
		{
			++this->ticks;
			if (this->ticks >= 2 && *this->window_ != nullptr)
			{
				(*this->window_)->close();
			}
		}

		void on_activated() override {}
		void on_deactivated() override {}
		void on_suspending() override {}
		void on_resuming() override {}
		void on_window_moved() const override {}
		void on_window_size_changed(int width, int height) override
		{
			this->last_size = Vector2I(width, height);
		}
		void on_key_down(Key) const override {}
		void on_key_up(Key) const override {}
		void on_text(char32_t) const override {}
		void on_mouse_move(int, int) const override {}
		void on_mouse_button_down(MouseButton) const override {}
		void on_mouse_button_up(MouseButton) const override {}
		void on_mouse_wheel(float) const override {}
		void on_mouse_wheel_horizontal(float) const override {}
		void on_touch_down(uint32_t, int, int) const override {}
		void on_touch_move(uint32_t, int, int) const override {}
		void on_touch_up(uint32_t, int, int) const override {}
		void on_touch_cancel(uint32_t) const override {}

		int ticks = 0;
		Vector2I last_size;

	private:
		Window** window_ = nullptr;
	};
}

TEST_SUITE("SdlWindowTests")
{
	TEST_CASE("SDL scancode, mouse button, and cursor shape translation")
	{
		CHECK(key_from_sdl_scancode(SDL_SCANCODE_A) == Key::a);
		CHECK(key_from_sdl_scancode(SDL_SCANCODE_Z) == Key::z);
		CHECK(key_from_sdl_scancode(SDL_SCANCODE_0) == Key::digit_0);
		CHECK(key_from_sdl_scancode(SDL_SCANCODE_F12) == Key::f12);
		CHECK(key_from_sdl_scancode(SDL_SCANCODE_RETURN) == Key::enter);
		CHECK(key_from_sdl_scancode(SDL_SCANCODE_KP_ENTER) == Key::enter);
		CHECK(key_from_sdl_scancode(SDL_SCANCODE_LSHIFT) == Key::shift);
		CHECK(key_from_sdl_scancode(SDL_SCANCODE_RSHIFT) == Key::shift);
		CHECK(key_from_sdl_scancode(SDL_SCANCODE_NONUSBACKSLASH) ==
			Key::international_backslash);
		CHECK(key_from_sdl_scancode(SDL_SCANCODE_UNKNOWN) == Key::none);

		CHECK_FALSE(is_right_sdl_modifier(SDL_SCANCODE_LSHIFT));
		CHECK(is_right_sdl_modifier(SDL_SCANCODE_RSHIFT));
		CHECK(is_right_sdl_modifier(SDL_SCANCODE_RCTRL));
		CHECK(is_right_sdl_modifier(SDL_SCANCODE_RALT));

		CHECK(mouse_button_from_sdl(SDL_BUTTON_LEFT) == MouseButton::left);
		CHECK(mouse_button_from_sdl(SDL_BUTTON_RIGHT) == MouseButton::right);
		CHECK(mouse_button_from_sdl(SDL_BUTTON_MIDDLE) == MouseButton::middle);
		CHECK(mouse_button_from_sdl(SDL_BUTTON_X1) == MouseButton::x1);
		CHECK(mouse_button_from_sdl(SDL_BUTTON_X2) == MouseButton::x2);
		CHECK_FALSE(mouse_button_from_sdl(99u).has_value());

		CHECK(sdl_cursor_for(CursorShape::arrow) == SDL_SYSTEM_CURSOR_DEFAULT);
		CHECK(sdl_cursor_for(CursorShape::hand) == SDL_SYSTEM_CURSOR_POINTER);
		CHECK(sdl_cursor_for(CursorShape::text) == SDL_SYSTEM_CURSOR_TEXT);
		CHECK(sdl_cursor_for(CursorShape::crosshair) == SDL_SYSTEM_CURSOR_CROSSHAIR);
		CHECK(sdl_cursor_for(CursorShape::move) == SDL_SYSTEM_CURSOR_MOVE);
		CHECK(sdl_cursor_for(CursorShape::not_allowed) ==
			SDL_SYSTEM_CURSOR_NOT_ALLOWED);
	}

	TEST_CASE("utf8_from_wide encodes ASCII, BMP, supplementary code points, and rejects NUL")
	{
		CHECK(utf8_from_wide(L"Labrador") == "Labrador");
		CHECK(utf8_from_wide(L"") == "");
		CHECK(utf8_from_wide(L"\u6f22") == "\xE6\xBC\xA2");
		CHECK(utf8_from_wide(L"\U0001F680") == "\xF0\x9F\x9A\x80");

		const std::wstring with_nul(L"a\0b", 3u);
		CHECK_THROWS_AS(static_cast<void>(utf8_from_wide(with_nul)),
			std::invalid_argument);
	}

	TEST_CASE("SDL3 hidden Window lifecycle, title, resize, cursor, and pump_until_quit")
	{
		Window* window_ptr = nullptr;
		ClosingNotify notify(&window_ptr);

		WindowOptions options;
		options.window_title = L"SDL3 Test Window";
		options.client_size = Vector2I(400, 300);
		options.visible = false;

		Window window(options, &notify);
		window_ptr = &window;
		CHECK(window.handle() != nullptr);

		window.set_title(L"Updated Title");
		SDL_Window* const sdl_window = static_cast<SDL_Window*>(window.handle());
		CHECK(std::string(SDL_GetWindowTitle(sdl_window)) == "Updated Title");
		const std::wstring bad_title(L"bad\0title", 9u);
		CHECK_THROWS_AS(window.set_title(bad_title), std::invalid_argument);

		window.set_cursor_shape(CursorShape::hand);
		CHECK(window.cursor_shape() == CursorShape::hand);
		CHECK_THROWS_AS(window.set_cursor_shape(static_cast<CursorShape>(99)),
			std::invalid_argument);
		CHECK(window.cursor_shape() == CursorShape::hand);
		window.set_cursor_visible(false);
		window.set_cursor_visible(true);
		window.set_cursor_confined(true);
		window.set_cursor_confined(false);

		window.resize_client(Vector2I(480, 320));
		int pixel_width = 0;
		int pixel_height = 0;
		CHECK(SDL_GetWindowSizeInPixels(sdl_window, &pixel_width, &pixel_height));
		CHECK(notify.last_size == Vector2I(pixel_width, pixel_height));

		window.pump_until_quit();
		CHECK(notify.ticks == 2);
		CHECK(window.handle() == nullptr);
		CHECK(window.exit_code() == 0);
		CHECK_NOTHROW(window.set_cursor_shape(static_cast<CursorShape>(99)));
		CHECK(window.cursor_shape() == CursorShape::hand);
	}

	TEST_CASE("SDL3 hidden fullscreen window keeps client_size and validates icon resource")
	{
		Window* window_ptr = nullptr;
		ClosingNotify notify(&window_ptr);

		WindowOptions hidden_fullscreen;
		hidden_fullscreen.window_title = L"SDL3 Hidden Fullscreen Test";
		hidden_fullscreen.client_size = Vector2I(400, 300);
		hidden_fullscreen.visible = false;
		hidden_fullscreen.fullscreen = true;
		Window window(hidden_fullscreen, &notify);
		SDL_Window* const sdl_window = static_cast<SDL_Window*>(window.handle());
		int pixel_width = 0;
		int pixel_height = 0;
		REQUIRE(SDL_GetWindowSizeInPixels(sdl_window, &pixel_width, &pixel_height));
		CHECK(pixel_width == 400);
		CHECK(pixel_height == 300);

		WindowOptions empty_icon = hidden_fullscreen;
		empty_icon.window_icon_resource = L"";
		CHECK_THROWS_AS(Window(empty_icon, &notify), std::invalid_argument);

		WindowOptions nul_icon = hidden_fullscreen;
		nul_icon.window_icon_resource = std::wstring(L"a\0b", 3u);
		CHECK_THROWS_AS(Window(nul_icon, &notify), std::invalid_argument);

#if defined(_WIN32)
		WindowOptions missing_icon = hidden_fullscreen;
		missing_icon.window_icon_resource = L"LABRADOR_MISSING_ICON_RESOURCE";
		CHECK_THROWS_AS(Window(missing_icon, &notify), std::runtime_error);
#endif
	}

	TEST_CASE("SDL3 window dispatches pushed events and defers SDL_Window destruction")
	{
		class EventNotify final : public WindowNotify
		{
		public:
			explicit EventNotify(Window** ptr) : window_(ptr) {}
			bool veto = true;
			int close_requests = 0;
			int keys_down = 0;
			int text_chars = 0;
			int ticks = 0;

			void tick() override
			{
				++this->ticks;
				if (this->ticks >= 2 && *this->window_ != nullptr)
				{
					(*this->window_)->close();
				}
			}
			void on_activated() override {}
			void on_deactivated() override {}
			void on_suspending() override {}
			void on_resuming() override {}
			bool on_close_requested() override
			{
				++this->close_requests;
				return !this->veto;
			}
			void on_window_moved() const override {}
			void on_window_size_changed(int, int) override {}
			void on_key_down(Key) const override { ++const_cast<EventNotify*>(this)->keys_down; }
			void on_key_up(Key) const override {}
			void on_text(char32_t) const override { ++const_cast<EventNotify*>(this)->text_chars; }
			void on_mouse_move(int, int) const override {}
			void on_mouse_button_down(MouseButton) const override {}
			void on_mouse_button_up(MouseButton) const override {}
			void on_mouse_wheel(float) const override {}
			void on_mouse_wheel_horizontal(float) const override {}
			void on_touch_down(uint32_t, int, int) const override {}
			void on_touch_move(uint32_t, int, int) const override {}
			void on_touch_up(uint32_t, int, int) const override {}
			void on_touch_cancel(uint32_t) const override {}
		private:
			Window** window_;
		};

		Window* window_ptr = nullptr;
		EventNotify notify(&window_ptr);
		WindowOptions options;
		options.window_title = L"SDL3 Event Dispatch Test";
		options.client_size = Vector2I(320, 200);
		options.visible = false;
		Window window(options, &notify);
		window_ptr = &window;
		SDL_Window* const raw = static_cast<SDL_Window*>(window.handle());
		const SDL_WindowID id = SDL_GetWindowID(raw);

		SDL_Event key = {};
		key.type = SDL_EVENT_KEY_DOWN;
		key.key.windowID = id;
		key.key.scancode = SDL_SCANCODE_A;
		key.key.down = true;
		key.key.repeat = false;
		SDL_PushEvent(&key);

		SDL_Event text = {};
		text.type = SDL_EVENT_TEXT_INPUT;
		text.text.windowID = id;
		text.text.text = "Z";
		SDL_PushEvent(&text);

		SDL_Event close_req = {};
		close_req.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
		close_req.window.windowID = id;
		SDL_PushEvent(&close_req);

		window.pump_until_quit();
		CHECK(notify.keys_down >= 1);
		CHECK(notify.text_chars >= 1);
		CHECK(notify.close_requests == 1);
		CHECK(window.handle() == nullptr);
		CHECK(raw != nullptr);
	}
}
