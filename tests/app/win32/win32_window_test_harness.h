#pragma once

#include <doctest/doctest.h>

#include "engine/app/window.h"
#include "engine/render/text_encoding.h"

#include <Windows.h>
#include <chrono>
#include <functional>
#include <string>
#include <vector>

namespace labrador_test_win32_window
{
	using labrador::CursorShape;
	using labrador::Key;
	using labrador::MouseButton;
	using labrador::Window;
	using labrador::WindowNotify;
	using labrador::WindowOptions;

	// Saves and restores the thread cursor across a test case.
	struct CursorRestore
	{
		HCURSOR previous = GetCursor();
		CursorRestore() = default;
		~CursorRestore() { SetCursor(this->previous); }
		CursorRestore(const CursorRestore&) = delete;
		CursorRestore& operator=(const CursorRestore&) = delete;
	};

	// Saves and restores the thread's GetMessageExtraInfo value across a test case.
	struct MessageExtraInfoRestore
	{
		LPARAM previous = GetMessageExtraInfo();
		MessageExtraInfoRestore() = default;
		~MessageExtraInfoRestore() { SetMessageExtraInfo(this->previous); }
		MessageExtraInfoRestore(const MessageExtraInfoRestore&) = delete;
		MessageExtraInfoRestore& operator=(const MessageExtraInfoRestore&) = delete;
	};

	inline std::string size_entry(long width, long height)
	{
		return "size " + std::to_string(width) + "x" + std::to_string(height);
	}

	// Records what the window told it, in order.
	class RecordingNotify : public WindowNotify
	{
	public:
		std::vector<std::string> log;
		mutable labrador::Keyboard labels;
		void on_key_label(Key key, std::string_view label) const override
		{
			this->labels.on_key_label(key, label);
		}
		void on_key_labels_invalidated() const override
		{
			this->labels.on_key_labels_invalidated();
		}

		std::function<void()> on_tick;
		std::function<bool()> on_close;
		int close_requests = 0;

		bool on_close_requested() override
		{
			++this->close_requests;
			return this->on_close ? this->on_close() :
				WindowNotify::on_close_requested();
		}

		void tick() override
		{
			this->log.push_back("tick");
			if (this->on_tick)
			{
				this->on_tick();
			}
		}

		std::function<std::chrono::nanoseconds()> on_minimized_tick;

		std::chrono::nanoseconds tick_minimized() override
		{
			if (!this->on_minimized_tick)
			{
				return WindowNotify::tick_minimized();
			}
			this->log.push_back("minimized tick");
			return this->on_minimized_tick();
		}

		void on_activated() override { this->log.push_back("activated"); }
		void on_deactivated() override { this->log.push_back("deactivated"); }
		void on_suspending() override { this->log.push_back("suspending"); }
		void on_resuming() override { this->log.push_back("resuming"); }
		void on_window_moved() const override {}
		void on_window_size_changed(int width, int height) override
		{
			this->log.push_back(size_entry(width, height));
			if (this->on_size)
			{
				this->on_size();
			}
		}

		std::function<void()> on_size;

		mutable Key last_down = Key::none;
		mutable Key last_up = Key::none;
		mutable char32_t last_text = 0;
		mutable labrador::Keyboard keyboard;
		mutable labrador::Mouse mouse;
		void on_key_down(Key key) const override
		{
			this->last_down = key;
			this->keyboard.on_key_down(key);
		}
		void on_key_up(Key key) const override
		{
			this->last_up = key;
			this->keyboard.on_key_up(key);
		}
		void on_text(char32_t text) const override { this->last_text = text; }
		void on_mouse_move(int, int) const override {}
		void on_mouse_button_down(MouseButton button) const override { this->mouse.on_button_down(button); }
		void on_mouse_button_up(MouseButton button) const override { this->mouse.on_button_up(button); }
		void on_mouse_capture_lost() const override { this->mouse.cancel_buttons(); }
		void on_mouse_wheel(float) const override {}
		void on_mouse_wheel_horizontal(float) const override {}

		mutable std::vector<std::string> touches;
		void on_touch_down(uint32_t point, int x, int y) const override
		{
			this->touches.push_back("down " + std::to_string(point) + " " +
				std::to_string(x) + "," + std::to_string(y));
		}
		void on_touch_move(uint32_t point, int x, int y) const override
		{
			this->touches.push_back("move " + std::to_string(point) + " " +
				std::to_string(x) + "," + std::to_string(y));
		}
		void on_touch_up(uint32_t point, int x, int y) const override
		{
			this->touches.push_back("up " + std::to_string(point) + " " +
				std::to_string(x) + "," + std::to_string(y));
		}
		void on_touch_cancel(uint32_t point) const override
		{
			this->touches.push_back("cancel " + std::to_string(point));
		}
	};

	inline constexpr LPARAM extended_bit = LPARAM{ 1 } << 24;
	inline constexpr LPARAM previous_state_bit = LPARAM{ 1 } << 30;
	inline constexpr LPARAM transition_bit = LPARAM{ 1 } << 31;

	inline LPARAM key_down_lparam(unsigned int scan, bool extended = false)
	{
		return (static_cast<LPARAM>(scan) << 16) |
			(extended ? extended_bit : 0) | 1;
	}

	inline LPARAM key_up_lparam(unsigned int scan, bool extended = false)
	{
		return key_down_lparam(scan, extended) | previous_state_bit |
			transition_bit;
	}

	struct FocusLoss { UINT message; WPARAM parameter; };
	inline constexpr FocusLoss focus_losses[] = {
		{ WM_KILLFOCUS, 0 },
		{ WM_ACTIVATEAPP, FALSE },
		{ WM_POWERBROADCAST, PBT_APMSUSPEND },
		{ WM_SIZE, SIZE_MINIMIZED },
	};

	inline WindowOptions hidden_options()
	{
		WindowOptions options;
		options.window_class_name = L"LabradorWindowTests";
		options.window_title = L"window tests";
		options.client_size = labrador::Vector2I(64, 64);
		options.visible = false;
		return options;
	}

	inline HWND hwnd(const Window& window)
	{
		return static_cast<HWND>(window.handle());
	}

	inline bool class_is_registered()
	{
		WNDCLASSEXW info = {};
		info.cbSize = sizeof(WNDCLASSEXW);
		return GetClassInfoExW(GetModuleHandleW(nullptr),
			L"LabradorWindowTests", &info) != 0;
	}

	inline bool quit_is_queued()
	{
		MSG message = {};
		return PeekMessageW(&message, nullptr, WM_QUIT, WM_QUIT,
			PM_NOREMOVE) != 0;
	}
}
