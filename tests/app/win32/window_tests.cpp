#include "tests/app/win32/win32_window_test_harness.h"

#include <chrono>
#include <limits>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace labrador_test_win32_window;

TEST_CASE("native key labels refresh on layout messages and activation without changing keys")
{
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	window.refresh_key_labels();
	notify.labels.poll();
	REQUIRE(notify.labels.label(Key::escape).has_value());
	const std::string native_escape(*notify.labels.label(Key::escape));
	const uint64_t first = notify.labels.label_revision();
	CHECK(first > 0);
	window.refresh_key_labels();
	notify.labels.poll();
	CHECK(notify.labels.label_revision() == first);

	// A direct owner can observe refresh using a deliberately replaced
	// published fixture fact. The message carries the existing HKL; no OS
	// layout is loaded or activated by this test.
	notify.labels.on_key_label(Key::escape, "fixture label");
	notify.labels.poll();
	std::ignore = SendMessageW(hwnd(window), WM_INPUTLANGCHANGE, 0,
		reinterpret_cast<LPARAM>(GetKeyboardLayout(0)));
	window.refresh_key_labels();
	notify.labels.poll();
	CHECK(*notify.labels.label(Key::escape) == native_escape);
	CHECK(notify.labels.label_revision() == first + 2);
	CHECK(labrador::key_name(Key::escape) == "escape");
	CHECK_FALSE(notify.labels.state().is_down(Key::escape));

	notify.labels.on_key_label(Key::escape, "fixture label");
	notify.labels.poll();
	std::ignore = SendMessageW(hwnd(window), WM_ACTIVATEAPP, FALSE, 0);
	window.refresh_key_labels();
	notify.labels.poll();
	CHECK(*notify.labels.label(Key::escape) == "fixture label");

	std::ignore = SendMessageW(hwnd(window), WM_ACTIVATEAPP, TRUE, 0);
	window.refresh_key_labels();
	notify.labels.poll();
	CHECK(*notify.labels.label(Key::escape) == native_escape);
	CHECK(notify.labels.label_revision() == first + 4);
}

TEST_CASE("an ordinary close destroys the window and ends the pump")
{
	RecordingNotify notify;
	HWND handle = nullptr;
	{
		Window window(hidden_options(), &notify);
		handle = hwnd(window);
		REQUIRE(handle != nullptr);
		REQUIRE(IsWindow(handle));

		// WindowOptions::visible, which is how every case here stays off
		// the screen.
		CHECK_FALSE(IsWindowVisible(handle));

		window.close();

		// close() hides the window and stops returning its handle, while
		// keeping the native HWND alive until ~Window() so Application tears
		// down StateContext and Renderer before DestroyWindow runs.
		CHECK(IsWindow(handle));
		CHECK_FALSE(IsWindowVisible(handle));
		CHECK(hwnd(window) == nullptr);

		// And the quit it posted is what the pump returns on.
		window.pump_until_quit();
		CHECK(window.exit_code() == 0);

		// Calling pump_until_quit() again on an already-closed window returns
		// immediately instead of hanging.
		window.pump_until_quit();
		CHECK(window.exit_code() == 0);

		// Idempotent: nothing more to hide, nothing to post.
		window.close();
		CHECK_FALSE(quit_is_queued());
	}
	CHECK_FALSE(IsWindow(handle));
	CHECK_FALSE(class_is_registered());
}

TEST_CASE("native close requests allow ordinary closure by default")
{
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	SUBCASE("X and an ordinary close request")
	{
		SendMessageW(hwnd(window), WM_CLOSE, 0, 0);
	}
	SUBCASE("system-menu close, including Alt+F4")
	{
		SendMessageW(hwnd(window), WM_SYSCOMMAND, SC_CLOSE, 0);
	}
	CHECK(notify.close_requests == 1);
	CHECK(window.handle() == nullptr);
	window.pump_until_quit();
	CHECK_FALSE(quit_is_queued());
}

TEST_CASE("a declined close keeps running and later requests ask again")
{
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	notify.on_close = []() { return false; };
	SendMessageW(hwnd(window), WM_CLOSE, 0, 0);
	SendMessageW(hwnd(window), WM_SYSCOMMAND, SC_CLOSE, 0);
	CHECK(notify.close_requests == 2);
	CHECK(IsWindow(hwnd(window)));
	CHECK_FALSE(quit_is_queued());
	// The game's final answer does not consult the request callback.
	window.close();
	CHECK(notify.close_requests == 2);
	window.pump_until_quit();
}

TEST_CASE("a close handler may close finally or pump a recursive request")
{
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	SUBCASE("final close inside the callback")
	{
		notify.on_close = [&]()
			{
				window.close();
				return true;
			};
		SendMessageW(hwnd(window), WM_CLOSE, 0, 0);
		CHECK(window.handle() == nullptr);
		window.pump_until_quit();
	}
	SUBCASE("recursive requests are ignored until the callback returns")
	{
		notify.on_close = [&]()
			{
				SendMessageW(hwnd(window), WM_CLOSE, 0, 0);
				return false;
			};
		SendMessageW(hwnd(window), WM_CLOSE, 0, 0);
		CHECK(IsWindow(hwnd(window)));
		window.close();
		window.pump_until_quit();
	}
	CHECK(notify.close_requests == 1);
	CHECK_FALSE(quit_is_queued());
}

TEST_CASE("a throwing close handler uses the ordinary stored failure route")
{
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	notify.on_close = []() -> bool { throw std::runtime_error("close failed"); };
	SendMessageW(hwnd(window), WM_CLOSE, 0, 0);
	CHECK(window.handle() == nullptr);
	CHECK(notify.close_requests == 1);
	CHECK_THROWS_WITH_AS(window.pump_until_quit(), "close failed", std::runtime_error);
	CHECK_FALSE(quit_is_queued());
}

TEST_CASE("leaving scope with the window still up destroys it")
{
	// The shape of every exit that is not the pump returning: the owner is
	// unwound while the native window still exists. Afterwards the native
	// window and its class are gone, and nothing the teardown sent reached
	// the destroyed owner.
	RecordingNotify notify;
	HWND handle = nullptr;
	size_t told_before_teardown = 0;
	{
		Window window(hidden_options(), &notify);
		handle = hwnd(window);
		REQUIRE(IsWindow(handle));
		told_before_teardown = notify.log.size();
	}

	CHECK_FALSE(IsWindow(handle));
	CHECK(notify.close_requests == 0);
	CHECK_FALSE(class_is_registered());

	// Nothing DestroyWindow sent reached the owner. By the time the
	// destructor runs, in Application's case, the services those handlers
	// touch are already gone.
	CHECK(notify.log.size() == told_before_teardown);

	// And nothing was posted. The next thing the samples do on this path is
	// MessageBoxA, whose modal loop returns at once on a queued WM_QUIT.
	CHECK_FALSE(quit_is_queued());
}

TEST_CASE("a startup failure after the window is up leaves no window behind")
{
	// Application::initialize opens the window first and creates the device
	// second, and load_manifest runs after both. A throw from either unwinds
	// through here.
	RecordingNotify notify;
	HWND handle = nullptr;
	try
	{
		Window window(hidden_options(), &notify);
		handle = hwnd(window);
		REQUIRE(IsWindow(handle));
		throw std::runtime_error("create_device failed");
	}
	catch (const std::runtime_error&)
	{
	}

	CHECK_FALSE(IsWindow(handle));
	CHECK_FALSE(quit_is_queued());
}

TEST_CASE("an exception out of the loop leaves no window behind")
{
	// tick() is a state's update() by way of Application, and a state may
	// throw. The pump does not catch it, which is right (T6) - and then the
	// Window is destroyed with the native window still up.
	RecordingNotify notify;
	notify.on_tick = []() { throw std::runtime_error("update failed"); };

	HWND handle = nullptr;
	{
		Window window(hidden_options(), &notify);
		handle = hwnd(window);
		CHECK_THROWS_AS(window.pump_until_quit(), std::runtime_error);
		CHECK(IsWindow(handle));
	}

	CHECK_FALSE(IsWindow(handle));
	CHECK_FALSE(quit_is_queued());
}

TEST_CASE("a handler that throws on a dispatched message closes the window, and the pump rethrows")
{
	// A posted WM_SIZE reaches window_proc through DispatchMessage, which is
	// user32's frame and not one an exception may cross. The window keeps it
	// and the loop ends without another tick.
	RecordingNotify notify;
	notify.on_size = []() { throw std::runtime_error("resize failed"); };

	HWND handle = nullptr;
	{
		Window window(hidden_options(), &notify);
		handle = hwnd(window);
		notify.log.clear();
		REQUIRE(PostMessageW(handle, WM_SIZE, SIZE_RESTORED,
			MAKELPARAM(80, 80)) != FALSE);

		CHECK_THROWS_WITH_AS(window.pump_until_quit(), "resize failed",
			std::runtime_error);
		CHECK(notify.log == std::vector<std::string>{ "size 80x80" });
		CHECK_FALSE(IsWindow(handle));
		CHECK(hwnd(window) == nullptr);
	}

	CHECK_FALSE(class_is_registered());
	CHECK_FALSE(quit_is_queued());
}

TEST_CASE("a handler that throws on a sent message closes the window, and the next pump rethrows")
{
	// SetWindowPos sends its WM_SIZE straight to window_proc, with no pump
	// on the stack. The call returns, the window is gone, every later call
	// does nothing, and the loop rethrows before its first tick.
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	const HWND handle = hwnd(window);
	notify.on_size = []() { throw std::runtime_error("resize failed"); };
	notify.log.clear();

	// Past the smallest window, so the size changes and Windows reports it.
	CHECK_NOTHROW(window.resize_client(labrador::Vector2I(400, 300)));
	REQUIRE(notify.log.size() == 1);
	CHECK(notify.log[0].rfind("size ", 0) == 0);
	CHECK_FALSE(IsWindow(handle));
	CHECK(hwnd(window) == nullptr);

	CHECK_THROWS_WITH_AS(window.pump_until_quit(), "resize failed",
		std::runtime_error);
	CHECK(notify.log.size() == 1);
	CHECK_FALSE(quit_is_queued());
}

TEST_CASE("a handler that throws while the window is made leaves nothing behind")
{
	// Created hidden and full screen, the window reports the size it asked
	// for before the constructor returns. A handler throwing there is the
	// constructor's exception, with no window and no class left over.
	RecordingNotify notify;
	notify.on_size = []() { throw std::runtime_error("first size refused"); };
	WindowOptions options = hidden_options();
	options.fullscreen = true;

	CHECK_THROWS_WITH_AS(Window(options, &notify), "first size refused",
		std::runtime_error);
	CHECK_FALSE(notify.log.empty());
	CHECK(FindWindowW(L"LabradorWindowTests", nullptr) == nullptr);
	CHECK_FALSE(class_is_registered());
	CHECK_FALSE(quit_is_queued());
}

TEST_CASE("every call after the window has closed does nothing")
{
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	window.close();
	window.pump_until_quit();
	notify.log.clear();

	CHECK_NOTHROW(window.resize_client(labrador::Vector2I(96, 80)));
	CHECK_NOTHROW(window.enter_fullscreen());
	CHECK_NOTHROW(window.leave_fullscreen(labrador::Vector2I(96, 80)));
	CHECK_NOTHROW(window.set_cursor_visible(false));
	CHECK_NOTHROW(window.set_cursor_confined(true));
	CHECK_NOTHROW(window.close());

	CHECK(notify.log.empty());
	CHECK(hwnd(window) == nullptr);
	CHECK_FALSE(quit_is_queued());
}

TEST_CASE("the class name is free again once the window is gone")
{
	// Sequential, not simultaneous - two windows alive at once still need two
	// names, which the header says. What this pins is that one name serves
	// one window after another, which a registration nobody undid would not.
	RecordingNotify notify;
	{
		Window first(hidden_options(), &notify);
		CHECK(class_is_registered());
	}
	CHECK_FALSE(class_is_registered());
	{
		Window second(hidden_options(), &notify);
		CHECK(hwnd(second) != nullptr);
	}
	CHECK_FALSE(class_is_registered());
}

TEST_CASE("restoring from minimised delivers the new size, then the resume")
{
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	notify.log.clear();

	// Minimised, then restored straight into a maximised 1024x768 - which is
	// one WM_SIZE, and the first the window has seen since it went away. A
	// window restored from the taskbar into the maximised state it held
	// before, or restored after the monitor changed, arrives exactly so.
	SendMessageW(hwnd(window), WM_SIZE, SIZE_MINIMIZED, 0);
	SendMessageW(hwnd(window), WM_SIZE, SIZE_MAXIMIZED,
		MAKELPARAM(1024, 768));

	// The size before the resume: the resume is what reaches the state
	// stack, and a state hears the news into a shell that has finished
	// changing.
	CHECK(notify.log == std::vector<std::string>{
		"suspending", "size 1024x768", "resuming"});
}

TEST_CASE("a minimise is one suspend and a restore is one resume")
{
	// The collapsing the header describes: a second SIZE_MINIMIZED while
	// already minimised says nothing, and neither does a restore that was
	// never preceded by one.
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	notify.log.clear();

	SendMessageW(hwnd(window), WM_SIZE, SIZE_MINIMIZED, 0);
	SendMessageW(hwnd(window), WM_SIZE, SIZE_MINIMIZED, 0);
	SendMessageW(hwnd(window), WM_SIZE, SIZE_RESTORED, MAKELPARAM(64, 64));
	SendMessageW(hwnd(window), WM_SIZE, SIZE_RESTORED, MAKELPARAM(64, 64));

	CHECK(notify.log == std::vector<std::string>{
		"suspending", "size 64x64", "resuming", "size 64x64"});
}

TEST_CASE("a minimised window's loop calls the minimised tick and sleeps as long as it answers")
{
	// Minimised by the message alone, which is the state the loop reads: the
	// window stays hidden, and nothing is put on the taskbar.
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	SendMessageW(hwnd(window), WM_SIZE, SIZE_MINIMIZED, 0);
	notify.log.clear();

	// A fifth of a second of minimised ticks, each answering 20 ms. Ten fit
	// if every wait is exact; a loop that did not wait would run this many
	// thousands of times.
	const std::chrono::steady_clock::time_point start =
		std::chrono::steady_clock::now();
	notify.on_minimized_tick = [&]()
		{
			if (std::chrono::steady_clock::now() - start >=
				std::chrono::milliseconds(200))
			{
				window.close();
			}
			return std::chrono::nanoseconds(std::chrono::milliseconds(20));
		};

	window.pump_until_quit();

	const std::ptrdiff_t minimized_ticks = std::count(notify.log.begin(),
		notify.log.end(), std::string("minimized tick"));
	const std::ptrdiff_t ticks = std::count(notify.log.begin(),
		notify.log.end(), std::string("tick"));

	// The bound is loose on purpose. A wait may end early for a message
	// the system sends any window, and the timer it sleeps on is coarse, so
	// the count is neither exact nor near its ceiling - only far from a
	// spin.
	CHECK(minimized_ticks >= 2);
	CHECK(minimized_ticks <= 60);
	CHECK(ticks == 0);
}

TEST_CASE("a message ends a minimised wait at once, and the restored loop ticks again")
{
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	const HWND handle = hwnd(window);
	SendMessageW(handle, WM_SIZE, SIZE_MINIMIZED, 0);
	notify.log.clear();

	// The owner asks for ten seconds, which the loop cuts to its own
	// longest wait of one. The restore is posted from another thread 50 ms
	// after the first minimised tick, as the system would post it, and has
	// to end the wait there.
	std::jthread restorer;
	std::chrono::steady_clock::time_point start;
	notify.on_minimized_tick = [&]()
		{
			if (!restorer.joinable())
			{
				start = std::chrono::steady_clock::now();
				restorer = std::jthread([handle]()
					{
						std::this_thread::sleep_for(
							std::chrono::milliseconds(50));
						std::ignore = PostMessageW(handle, WM_SIZE,
							SIZE_RESTORED, MAKELPARAM(64, 64));
					});
			}
			return std::chrono::nanoseconds(std::chrono::seconds(10));
		};
	notify.on_tick = [&]() { window.close(); };

	window.pump_until_quit();
	const std::chrono::steady_clock::duration elapsed =
		std::chrono::steady_clock::now() - start;
	REQUIRE(restorer.joinable());
	restorer.join();

	// Minimised ticks first - one, or more if the system sent the window
	// something of its own meanwhile - then the restore in the order the
	// window always gives it, then the first ordinary tick, which closes
	// the window.
	const std::vector<std::string>::const_iterator first_other =
		std::find_if(notify.log.cbegin(), notify.log.cend(),
			[](const std::string& entry) { return entry != "minimized tick"; });
	CHECK(first_other != notify.log.cbegin());
	CHECK(std::vector<std::string>(first_other, notify.log.cend()) ==
		std::vector<std::string>{ "size 64x64", "resuming", "tick" });

	// Well inside the second the wait would have run to unwoken.
	CHECK(elapsed < std::chrono::milliseconds(800));
}

TEST_CASE("an owner with no minimised tick of its own gets tick, and no wait")
{
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	SendMessageW(hwnd(window), WM_SIZE, SIZE_MINIMIZED, 0);
	notify.log.clear();

	int ticks = 0;
	notify.on_tick = [&]()
		{
			ticks++;
			if (ticks == 3)
			{
				window.close();
			}
		};

	window.pump_until_quit();
	CHECK(ticks == 3);
}

TEST_CASE("a hidden window that is not minimised never gets the minimised tick")
{
	// WindowOptions::visible false is what a smoke test and a capture tool
	// run under, and both draw: hidden is not minimised.
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	notify.log.clear();

	notify.on_minimized_tick = []()
		{
			return std::chrono::nanoseconds(std::chrono::seconds(10));
		};
	int ticks = 0;
	notify.on_tick = [&]()
		{
			ticks++;
			if (ticks == 3)
			{
				window.close();
			}
		};

	window.pump_until_quit();
	CHECK(notify.log == std::vector<std::string>{ "tick", "tick", "tick" });
}



TEST_CASE("modern power notifications are idempotent and independent of minimize")
{
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	notify.log.clear();
	SendMessageW(hwnd(window), WM_POWERBROADCAST, PBT_APMSUSPEND, 0);
	SendMessageW(hwnd(window), WM_POWERBROADCAST, PBT_APMSUSPEND, 0);
	SUBCASE("automatic resume followed by user resume")
	{
		SendMessageW(hwnd(window), WM_POWERBROADCAST, PBT_APMRESUMEAUTOMATIC, 0);
		SendMessageW(hwnd(window), WM_POWERBROADCAST, PBT_APMRESUMESUSPEND, 0);
		CHECK(notify.log == std::vector<std::string>{ "suspending", "resuming" });
	}
	SUBCASE("restore during power suspension stays suspended")
	{
		SendMessageW(hwnd(window), WM_SIZE, SIZE_MINIMIZED, 0);
		SendMessageW(hwnd(window), WM_SIZE, SIZE_RESTORED, MAKELPARAM(64, 64));
		CHECK(notify.log == std::vector<std::string>{ "suspending", "size 64x64" });
		SendMessageW(hwnd(window), WM_POWERBROADCAST, PBT_APMRESUMEAUTOMATIC, 0);
		CHECK(notify.log.back() == "resuming");
	}
	SUBCASE("power resume while minimized waits for restore")
	{
		SendMessageW(hwnd(window), WM_SIZE, SIZE_MINIMIZED, 0);
		SendMessageW(hwnd(window), WM_POWERBROADCAST, PBT_APMRESUMEAUTOMATIC, 0);
		SendMessageW(hwnd(window), WM_POWERBROADCAST, PBT_APMRESUMESUSPEND, 0);
		CHECK(notify.log == std::vector<std::string>{ "suspending" });
		SendMessageW(hwnd(window), WM_SIZE, SIZE_RESTORED, MAKELPARAM(64, 64));
		CHECK(notify.log == std::vector<std::string>{ "suspending", "size 64x64", "resuming" });
	}
}

TEST_CASE("WM_ACTIVATE and WM_ACTIVATEAPP deduplicate activation transitions")
{
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	notify.log.clear();

	SendMessageW(hwnd(window), WM_ACTIVATE, WA_ACTIVE, 0);
	SendMessageW(hwnd(window), WM_ACTIVATEAPP, TRUE, 0);
	SendMessageW(hwnd(window), WM_ACTIVATE, WA_INACTIVE, 0);
	SendMessageW(hwnd(window), WM_ACTIVATEAPP, FALSE, 0);

	CHECK(notify.log == std::vector<std::string>{ "activated", "deactivated" });
}

TEST_CASE("closing during WM_SIZE restore suppresses on_resuming")
{
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	SendMessageW(hwnd(window), WM_SIZE, SIZE_MINIMIZED, 0);
	notify.log.clear();

	notify.on_size = [&]() { window.close(); };
	SendMessageW(hwnd(window), WM_SIZE, SIZE_RESTORED, MAKELPARAM(64, 64));

	CHECK(notify.log == std::vector<std::string>{ "size 64x64" });
}

