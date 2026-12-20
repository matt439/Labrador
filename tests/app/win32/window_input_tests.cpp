#include "tests/app/win32/win32_window_test_harness.h"

#include <cstddef>
#include <string>
#include <vector>

using namespace labrador_test_win32_window;

TEST_CASE("keyboard messages map physical positions independently of their characters")
{
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	struct Mapping { WPARAM key; unsigned int scan; bool extended; Key expected; };
	const Mapping mappings[] = {
		{ 'Z', 0x11, false, Key::w }, // AZERTY
		{ 'Q', 0x1e, false, Key::a },
		{ 'Y', 0x2c, false, Key::z }, // QWERTZ
		{ VK_OEM_1, 0x27, false, Key::semicolon },
		{ VK_OEM_102, 0x56, false, Key::international_backslash },
		{ VK_HOME, 0x47, false, Key::numpad_7 }, // NumLock off
		{ VK_NUMPAD7, 0x47, false, Key::numpad_7 },
		{ VK_HOME, 0x47, true, Key::home },
		{ VK_DELETE, 0x53, false, Key::numpad_decimal },
		{ VK_DELETE, 0x53, true, Key::del },
		{ VK_DIVIDE, 0x35, true, Key::numpad_divide },
		{ VK_RETURN, 0x1c, true, Key::enter },
		{ VK_CONTROL, 0x1d, true, Key::control },
		{ VK_PAUSE, 0x45, false, Key::pause },
		{ VK_NUMLOCK, 0x45, true, Key::num_lock },
		{ VK_SNAPSHOT, 0x37, true, Key::print_screen },
		{ 'W', 0x00, false, Key::none },
	};
	for (const Mapping& mapping : mappings)
	{
		const LPARAM position = key_down_lparam(mapping.scan, mapping.extended);
		SendMessageW(hwnd(window), WM_KEYDOWN, mapping.key, position);
		SendMessageW(hwnd(window), WM_KEYUP, mapping.key, position | transition_bit);
		CHECK(notify.last_down == mapping.expected);
		CHECK(notify.last_up == mapping.expected);
	}
	SendMessageW(hwnd(window), WM_SYSKEYDOWN, VK_MENU, key_down_lparam(0x38));
	CHECK(notify.last_down == Key::alt);

	// F10 and Alt alone arrive as the SYS pair, and are keys like any other,
	// down then up.
	for (const Mapping& mapping : { Mapping{ VK_F10, 0x44, false, Key::f10 },
		Mapping{ VK_MENU, 0x38, false, Key::alt } })
	{
		notify.last_down = Key::none;
		notify.last_up = Key::none;
		SendMessageW(hwnd(window), WM_SYSKEYDOWN, mapping.key,
			key_down_lparam(mapping.scan));
		CHECK(notify.last_down == mapping.expected);
		CHECK(notify.last_up == Key::none);
		SendMessageW(hwnd(window), WM_SYSKEYUP, mapping.key,
			key_up_lparam(mapping.scan));
		CHECK(notify.last_up == mapping.expected);
	}

	SendMessageW(hwnd(window), WM_CHAR, L'z', 1);
	CHECK(notify.last_text == U'z');
}

TEST_CASE("the ISO extra key reaches keyboard edges through the Win32 window")
{
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	notify.keyboard.set_focused(true);
	notify.keyboard.poll();
	notify.keyboard.poll();
	SendMessageW(hwnd(window), WM_KEYDOWN, VK_OEM_102, key_down_lparam(0x56));
	notify.keyboard.poll();
	CHECK(notify.last_down == Key::international_backslash);
	CHECK(notify.keyboard.pressed(Key::international_backslash));
	CHECK_FALSE(notify.keyboard.held(Key::backslash));
	SendMessageW(hwnd(window), WM_KEYDOWN, VK_OEM_102,
		key_down_lparam(0x56) | previous_state_bit);
	notify.keyboard.poll();
	CHECK(notify.keyboard.held(Key::international_backslash));
	CHECK_FALSE(notify.keyboard.pressed(Key::international_backslash));
	SendMessageW(hwnd(window), WM_KEYUP, VK_OEM_102, key_up_lparam(0x56));
	notify.keyboard.poll();
	CHECK(notify.last_up == Key::international_backslash);
	CHECK(notify.keyboard.released(Key::international_backslash));
	CHECK_FALSE(notify.keyboard.held(Key::international_backslash));
	SendMessageW(hwnd(window), WM_CHAR, L'<', 1);
	CHECK(notify.last_text == U'<');
}

TEST_CASE("UTF-16 character assembly belongs to each hidden window")
{
	RecordingNotify first_notify;
	Window first(hidden_options(), &first_notify);
	RecordingNotify second_notify;
	WindowOptions second_options = hidden_options();
	second_options.window_class_name += L"Second";
	Window second(second_options, &second_notify);

	SendMessageW(hwnd(first), WM_CHAR, 0xD83D, 1);
	CHECK(first_notify.last_text == 0);
	SendMessageW(hwnd(second), WM_CHAR, 0xDE00, 1);
	CHECK(second_notify.last_text == char32_t(0xDE00));
	SendMessageW(hwnd(first), WM_CHAR, 0xDE00, 1);
	CHECK(first_notify.last_text == char32_t(0x1F600));
}

TEST_CASE("pending UTF-16 assembly survives unrelated focus and suspension messages")
{
	for (const FocusLoss& loss : focus_losses)
	{
		RecordingNotify notify;
		Window window(hidden_options(), &notify);
		SendMessageW(hwnd(window), WM_CHAR, 0xD83D, 1);
		SendMessageW(hwnd(window), loss.message, loss.parameter, 0);
		CHECK(notify.last_text == 0);
		SendMessageW(hwnd(window), WM_CHAR, 0xDE00, 1);
		CAPTURE(loss.message);
		CHECK(notify.last_text == char32_t(0x1F600));
	}
}

TEST_CASE("modifier keys stay held until both physical sides are released")
{
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	notify.keyboard.set_focused(true);
	notify.keyboard.poll();
	notify.keyboard.poll();
	struct Modifier
	{
		WPARAM virtual_key;
		unsigned int left_scan;
		unsigned int right_scan;
		bool extended_right;
		Key key;
	};
	const Modifier modifiers[] = {
		{ VK_SHIFT, 0x2a, 0x36, false, Key::shift },
		{ VK_CONTROL, 0x1d, 0x1d, true, Key::control },
		{ VK_MENU, 0x38, 0x38, true, Key::alt },
	};
	for (const Modifier& modifier : modifiers)
	{
		for (const bool right_first : { false, true })
		{
			CAPTURE(static_cast<int>(modifier.key));
			CAPTURE(right_first);
			const auto send_key = [&](bool right, bool down)
				{
					const unsigned int scan = right
						? modifier.right_scan : modifier.left_scan;
					const bool extended = right && modifier.extended_right;
					const UINT message = modifier.key == Key::alt
						? (down ? WM_SYSKEYDOWN : WM_SYSKEYUP)
						: (down ? WM_KEYDOWN : WM_KEYUP);
					SendMessageW(hwnd(window), message, modifier.virtual_key,
						down ? key_down_lparam(scan, extended)
							: key_up_lparam(scan, extended));
					notify.keyboard.poll();
				};

			send_key(right_first, true);
			CHECK(notify.keyboard.pressed(modifier.key));
			send_key(right_first, true);
			CHECK_FALSE(notify.keyboard.pressed(modifier.key));
			send_key(!right_first, true);
			CHECK(notify.keyboard.held(modifier.key));
			CHECK_FALSE(notify.keyboard.pressed(modifier.key));
			send_key(right_first, false);
			CHECK(notify.keyboard.held(modifier.key));
			CHECK_FALSE(notify.keyboard.released(modifier.key));
			send_key(!right_first, false);
			CHECK_FALSE(notify.keyboard.held(modifier.key));
			CHECK(notify.keyboard.released(modifier.key));
			send_key(!right_first, false);
			CHECK_FALSE(notify.keyboard.released(modifier.key));
		}
	}
}

TEST_CASE("focus and suspension loss discard remembered modifier sides")
{
	for (const FocusLoss& loss : focus_losses)
	{
		RecordingNotify notify;
		Window window(hidden_options(), &notify);
		SendMessageW(hwnd(window), WM_KEYDOWN, VK_CONTROL,
			key_down_lparam(0x1d));
		SendMessageW(hwnd(window), loss.message, loss.parameter, 0);
		notify.last_up = Key::none;
		// A right-side press after the loss cannot inherit the left-side
		// hold, whose key-up went to another window while this one was away.
		SendMessageW(hwnd(window), WM_KEYDOWN, VK_CONTROL,
			key_down_lparam(0x1d, true));
		SendMessageW(hwnd(window), WM_KEYUP, VK_CONTROL,
			key_up_lparam(0x1d, true));
		CAPTURE(loss.message);
		CHECK(notify.last_up == Key::control);
	}
}

TEST_CASE("modifier sides belong to each window")
{
	RecordingNotify first_notify;
	Window first(hidden_options(), &first_notify);
	RecordingNotify second_notify;
	WindowOptions second_options = hidden_options();
	second_options.window_class_name += L"Second";
	Window second(second_options, &second_notify);
	SendMessageW(hwnd(first), WM_KEYDOWN, VK_SHIFT, key_down_lparam(0x2a));
	SendMessageW(hwnd(second), WM_KEYDOWN, VK_SHIFT, key_down_lparam(0x36));
	SendMessageW(hwnd(second), WM_KEYUP, VK_SHIFT, key_up_lparam(0x36));
	CHECK(second_notify.last_up == Key::shift);
}

TEST_CASE("a native click between polls keeps both edges and no held button")
{
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	notify.mouse.set_focused(true);
	notify.mouse.poll();
	notify.mouse.poll();
	SendMessageW(hwnd(window), WM_LBUTTONDOWN, MK_LBUTTON, 0);
	SendMessageW(hwnd(window), WM_LBUTTONUP, 0, 0);
	notify.mouse.poll();
	CHECK(notify.mouse.pressed(MouseButton::left));
	CHECK(notify.mouse.released(MouseButton::left));
	CHECK_FALSE(notify.mouse.held(MouseButton::left));
	CHECK(GetCapture() == nullptr);
	notify.mouse.poll();
	CHECK_FALSE(notify.mouse.pressed(MouseButton::left));
	CHECK_FALSE(notify.mouse.released(MouseButton::left));
}

TEST_CASE("native capture cancellation discards a short click before its poll")
{
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	notify.mouse.set_focused(true);
	notify.mouse.poll();
	notify.mouse.poll();
	SendMessageW(hwnd(window), WM_LBUTTONDOWN, MK_LBUTTON, 0);
	SendMessageW(hwnd(window), WM_LBUTTONUP, 0, 0);
	SendMessageW(hwnd(window), WM_RBUTTONDOWN, MK_RBUTTON, 0);
	SendMessageW(hwnd(window), WM_CANCELMODE, 0, 0);
	notify.mouse.poll();
	for (const MouseButton button : { MouseButton::left, MouseButton::right })
	{
		CHECK_FALSE(notify.mouse.pressed(button));
		CHECK_FALSE(notify.mouse.released(button));
		CHECK_FALSE(notify.mouse.held(button));
	}
}

TEST_CASE("capture cancellation and transfer clear buttons without a normal release")
{
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	notify.mouse.set_focused(true);
	notify.mouse.poll();
	SendMessageW(hwnd(window), WM_LBUTTONDOWN, MK_LBUTTON, 0);
	SendMessageW(hwnd(window), WM_RBUTTONDOWN, MK_LBUTTON | MK_RBUTTON, 0);
	notify.mouse.poll();
	REQUIRE(notify.mouse.held(MouseButton::left));
	REQUIRE(notify.mouse.held(MouseButton::right));
	const labrador::MouseState before = notify.mouse.state();
	SUBCASE("cancel mode")
	{
		SendMessageW(hwnd(window), WM_CANCELMODE, 0, 0);
	}
	SUBCASE("same-thread capture transfer")
	{
		WindowOptions other_options = hidden_options();
		other_options.window_class_name += L"Other";
		Window other(other_options, &notify);
		SetCapture(hwnd(other));
		REQUIRE(GetCapture() == hwnd(other));
		ReleaseCapture();
	}
	notify.mouse.poll();
	CHECK(notify.mouse.focused());
	for (const MouseButton button : { MouseButton::left, MouseButton::right })
	{
		CHECK_FALSE(notify.mouse.held(button));
		CHECK_FALSE(notify.mouse.released(button));
		CHECK_FALSE(labrador::released(notify.mouse.state(), before, button));
	}
	notify.mouse.poll();
	SendMessageW(hwnd(window), WM_LBUTTONDOWN, MK_LBUTTON, 0);
	notify.mouse.poll();
	CHECK(notify.mouse.pressed(MouseButton::left));
	SendMessageW(hwnd(window), WM_LBUTTONUP, 0, 0);
	notify.mouse.poll();
	CHECK(notify.mouse.released(MouseButton::left));
	CHECK(GetCapture() == nullptr);
}


TEST_CASE("mouse messages Windows made from a touch are dropped, and a pen's are kept")
{
	// GetMessageExtraInfo is the thread's, and a sent message is handled on
	// this thread, so setting it here is what the window reads.
	MessageExtraInfoRestore restore_extra_info;
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	notify.mouse.set_focused(true);
	notify.mouse.poll();

	SetMessageExtraInfo(static_cast<LPARAM>(0xFF515780u));
	SendMessageW(hwnd(window), WM_LBUTTONDOWN, MK_LBUTTON, 0);
	notify.mouse.poll();
	CHECK_FALSE(notify.mouse.held(MouseButton::left));
	CHECK(GetCapture() == nullptr);
	SendMessageW(hwnd(window), WM_LBUTTONUP, 0, 0);

	SetMessageExtraInfo(static_cast<LPARAM>(0xFF515700u));
	SendMessageW(hwnd(window), WM_LBUTTONDOWN, MK_LBUTTON, 0);
	notify.mouse.poll();
	CHECK(notify.mouse.held(MouseButton::left));
	SendMessageW(hwnd(window), WM_LBUTTONUP, 0, 0);

	SetMessageExtraInfo(0);
	notify.mouse.poll();
	CHECK_FALSE(notify.mouse.held(MouseButton::left));
	CHECK(GetCapture() == nullptr);
}

TEST_CASE("a pointer Windows does not know as touch reaches nothing, and a lost capture cancels")
{
	// A made-up id is no kind of pointer to GetPointerType, which is the
	// question the window asks before anything reaches the touch calls -
	// and the reason that translation is asserted on its own, in
	// pointer_input_tests.cpp.
	RecordingNotify notify;
	Window window(hidden_options(), &notify);

	SendMessageW(hwnd(window), WM_POINTERDOWN,
		MAKEWPARAM(4321, POINTER_MESSAGE_FLAG_INCONTACT), MAKELPARAM(10, 10));
	SendMessageW(hwnd(window), WM_POINTERUP, MAKEWPARAM(4321, 0),
		MAKELPARAM(10, 10));
	CHECK(notify.touches.empty());

	// A lost capture is answered whatever the pointer was.
	SendMessageW(hwnd(window), WM_POINTERCAPTURECHANGED, MAKEWPARAM(4321, 0),
		0);
	CHECK(notify.touches == std::vector<std::string>{ "cancel 4321" });
}

