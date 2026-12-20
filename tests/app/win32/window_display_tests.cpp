#include "tests/app/win32/win32_window_test_harness.h"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

using namespace labrador_test_win32_window;

// FULL SCREEN, HIDDEN. A shown window's full-screen paths go through
// ShowWindow, which shows and activates, so they stay untested here: putting
// nothing on screen is what this file is for. These pin the hidden half.
namespace
{
	// No minimum track size, so WM_GETMINMAXINFO does not clamp the small
	// sizes these cases ask for.
	WindowOptions unclamped_hidden_options()
	{
		WindowOptions options = hidden_options();
		options.min_window_width = 0;
		options.min_window_height = 0;
		return options;
	}

	std::string last_size_report(const std::vector<std::string>& log)
	{
		for (std::vector<std::string>::const_reverse_iterator entry = log.rbegin();
			entry != log.rend(); ++entry)
		{
			if (entry->rfind("size ", 0) == 0)
			{
				return *entry;
			}
		}
		return "";
	}

	RECT monitor_of(HWND handle)
	{
		MONITORINFO info = {};
		info.cbSize = sizeof(MONITORINFO);
		REQUIRE(GetMonitorInfoW(MonitorFromWindow(handle,
			MONITOR_DEFAULTTONEAREST), &info) != 0);
		return info.rcMonitor;
	}

	RECT client_of(HWND handle)
	{
		RECT client = {};
		REQUIRE(GetClientRect(handle, &client) != FALSE);
		return client;
	}

	// Observe the activation request even when Windows leaves a hidden
	// window inactive anyway. The engine owns GWLP_USERDATA, so the probe
	// keeps its state in a separate property and forwards every message.
	class WindowPositionProbe
	{
	public:
		explicit WindowPositionProbe(HWND handle) : handle_(handle)
		{
			REQUIRE(SetPropW(handle, property_name(), this) != FALSE);
			this->previous_ = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
				handle, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(window_proc)));
			if (this->previous_ == nullptr)
			{
				RemovePropW(handle, property_name());
				FAIL("could not observe window position requests");
			}
		}

		~WindowPositionProbe()
		{
			SetWindowLongPtrW(this->handle_, GWLP_WNDPROC,
				reinterpret_cast<LONG_PTR>(this->previous_));
			RemovePropW(this->handle_, property_name());
		}

		WindowPositionProbe(const WindowPositionProbe&) = delete;
		WindowPositionProbe& operator=(const WindowPositionProbe&) = delete;

		bool observed() const { return this->observed_; }
		bool no_activation() const { return this->no_activation_; }

	private:
		static const wchar_t* property_name()
		{
			return L"LabradorWindowTestsPositionProbe";
		}

		static LRESULT CALLBACK window_proc(HWND handle, UINT message,
			WPARAM w_param, LPARAM l_param)
		{
			WindowPositionProbe* probe = static_cast<WindowPositionProbe*>(
				GetPropW(handle, property_name()));
			if (message == WM_WINDOWPOSCHANGING)
			{
				const WINDOWPOS* position = reinterpret_cast<const WINDOWPOS*>(l_param);
				probe->observed_ = true;
				probe->no_activation_ &= (position->flags & SWP_NOACTIVATE) != 0;
			}
			return CallWindowProcW(probe->previous_, handle, message, w_param, l_param);
		}

		HWND handle_;
		WNDPROC previous_ = nullptr;
		bool observed_ = false;
		bool no_activation_ = true;
	};
}

TEST_CASE("resizing a hidden window never requests activation")
{
	RecordingNotify notify;
	Window window(unclamped_hidden_options(), &notify);
	const HWND handle = hwnd(window);
	SUBCASE("windowed") {}
	SUBCASE("fullscreen") { window.enter_fullscreen(); }
	notify.log.clear();
	WindowPositionProbe probe(handle);

	window.resize_client(labrador::Vector2I(400, 300));

	CHECK(probe.observed());
	CHECK(probe.no_activation());
	CHECK_FALSE(IsWindowVisible(handle));
	CHECK(GetForegroundWindow() != handle);
	CHECK(notify.log == std::vector<std::string>{ "size 400x300" });
	const RECT client = client_of(handle);
	CHECK(client.right - client.left == 400);
	CHECK(client.bottom - client.top == 300);
}

TEST_CASE("what a hidden window reports before the constructor returns")
{
	// Window's constructor promises the first size report before it returns,
	// and on Windows that report is the WM_SIZE of the first show. A window
	// created hidden is never shown, so this pins what it reports instead.
	RecordingNotify notify;

	SUBCASE("a windowed one reports nothing, and has the client size it asked for")
	{
		// Windows sends an overlapped window its first WM_SIZE when it is
		// first shown, and SW_HIDE on a window that is already hidden is not
		// a show. Nothing corrects the caller, and nothing needs to while the
		// request is above the smallest window the system allows.
		WindowOptions options = unclamped_hidden_options();
		options.client_size = labrador::Vector2I(320, 240);
		Window window(options, &notify);
		CHECK(notify.log.empty());
		const RECT client = client_of(hwnd(window));
		CHECK(client.right - client.left == 320);
		CHECK(client.bottom - client.top == 240);
	}

	SUBCASE("a full-screen one reports the size it asked for, not the monitor's")
	{
		// A popup's first WM_SIZE comes from its creation, so the report is
		// made; with no show to maximise it, it is the requested size.
		WindowOptions options = unclamped_hidden_options();
		options.client_size = labrador::Vector2I(320, 240);
		options.fullscreen = true;
		Window window(options, &notify);
		CHECK(notify.log == std::vector<std::string>{ "size 320x240" });
		CHECK_FALSE(IsWindowVisible(hwnd(window)));
	}
}

TEST_CASE("a hidden window stays hidden and inactive through enter_fullscreen")
{
	RecordingNotify notify;
	Window window(unclamped_hidden_options(), &notify);
	const HWND handle = hwnd(window);
	notify.log.clear();

	window.enter_fullscreen();

	CHECK_FALSE(IsWindowVisible(handle));
	CHECK(GetForegroundWindow() != handle);
	CHECK(notify.log.end() == std::find(notify.log.begin(), notify.log.end(),
		"activated"));
	CHECK((GetWindowLongPtrW(handle, GWL_STYLE) & WS_POPUP) != 0);
	CHECK((GetWindowLongPtrW(handle, GWL_STYLE) & WS_CAPTION) == 0);

	const RECT monitor = monitor_of(handle);
	const LONG width = monitor.right - monitor.left;
	const LONG height = monitor.bottom - monitor.top;
	CHECK(last_size_report(notify.log) == size_entry(width, height));
	const RECT client = client_of(handle);
	CHECK(client.right - client.left == width);
	CHECK(client.bottom - client.top == height);

	SUBCASE("leave_fullscreen restores the frame and the client size without showing")
	{
		notify.log.clear();
		window.leave_fullscreen(labrador::Vector2I(320, 240));

		CHECK_FALSE(IsWindowVisible(handle));
		CHECK(GetForegroundWindow() != handle);
		const LONG_PTR style = GetWindowLongPtrW(handle, GWL_STYLE);
		CHECK((style & WS_OVERLAPPEDWINDOW) == WS_OVERLAPPEDWINDOW);
		CHECK((style & WS_POPUP) == 0);

		const RECT restored = client_of(handle);
		CHECK(restored.right - restored.left == 320);
		CHECK(restored.bottom - restored.top == 240);
		CHECK(last_size_report(notify.log) == "size 320x240");
	}
}

TEST_CASE("a shown window stays shown through enter_fullscreen and leave_fullscreen")
{
	// Shown without activation, so the case takes no focus it does not need.
	// Full screen itself activates, as ShowWindow's maximise does.
	RecordingNotify notify;
	Window window(unclamped_hidden_options(), &notify);
	const HWND handle = hwnd(window);
	ShowWindow(handle, SW_SHOWNOACTIVATE);
	REQUIRE(IsWindowVisible(handle));

	window.enter_fullscreen();
	CHECK(IsWindowVisible(handle));
	CHECK((GetWindowLongPtrW(handle, GWL_STYLE) & WS_VISIBLE) != 0);
	CHECK((GetWindowLongPtrW(handle, GWL_STYLE) & WS_POPUP) != 0);

	notify.log.clear();
	window.leave_fullscreen(labrador::Vector2I(320, 240));
	CHECK(IsWindowVisible(handle));
	const LONG_PTR style = GetWindowLongPtrW(handle, GWL_STYLE);
	CHECK((style & WS_VISIBLE) != 0);
	CHECK((style & WS_OVERLAPPEDWINDOW) == WS_OVERLAPPEDWINDOW);
	CHECK((style & WS_POPUP) == 0);
	const RECT client = client_of(handle);
	CHECK(client.right - client.left == 320);
	CHECK(client.bottom - client.top == 240);
	CHECK(last_size_report(notify.log) == "size 320x240");
	ShowWindow(handle, SW_HIDE);
}

TEST_CASE("an already-windowed leave_fullscreen is a resize and nothing else")
{
	RecordingNotify notify;
	Window window(unclamped_hidden_options(), &notify);
	const HWND handle = hwnd(window);
	notify.log.clear();

	window.leave_fullscreen(labrador::Vector2I(320, 240));

	CHECK_FALSE(IsWindowVisible(handle));
	CHECK(GetForegroundWindow() != handle);
	const RECT client = client_of(handle);
	CHECK(client.right - client.left == 320);
	CHECK(client.bottom - client.top == 240);
	CHECK(notify.log == std::vector<std::string>{ "size 320x240" });
}

// PER-MONITOR AWARENESS. Each case makes its thread per-monitor aware (v2,
// or v1 where it says so) before it creates a window and puts the thread back
// after, so the rest of
// the suite runs as the samples do. A sent message does not change a window's
// real DPI, which is why these assert on outer geometry rather than on client
// pixels at a new scale; that half is an attended run on a scaled display.
namespace
{
	class PerMonitorAware
	{
	public:
		explicit PerMonitorAware(DPI_AWARENESS_CONTEXT context =
			DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) :
			previous_(SetThreadDpiAwarenessContext(context))
		{
			// NULL is the call's failure: the thread kept its old awareness,
			// and a case would run unaware while appearing to test per-monitor
			// behaviour.
			REQUIRE(this->previous_ != nullptr);
		}

		~PerMonitorAware()
		{
			SetThreadDpiAwarenessContext(this->previous_);
		}

		PerMonitorAware(const PerMonitorAware&) = delete;
		PerMonitorAware& operator=(const PerMonitorAware&) = delete;

	private:
		DPI_AWARENESS_CONTEXT previous_;
	};

	SIZE window_extent(HWND handle)
	{
		RECT rect = {};
		REQUIRE(GetWindowRect(handle, &rect) != FALSE);
		return SIZE{ rect.right - rect.left, rect.bottom - rect.top };
	}

	// What the system's own arithmetic says the window would measure at
	// `dpi`, keeping the client it has now.
	SIZE expected_extent(HWND handle, UINT dpi)
	{
		RECT rect = client_of(handle);
		REQUIRE(AdjustWindowRectExForDpi(&rect,
			static_cast<DWORD>(GetWindowLongPtrW(handle, GWL_STYLE)), FALSE,
			static_cast<DWORD>(GetWindowLongPtrW(handle, GWL_EXSTYLE)),
			dpi) != 0);
		return SIZE{ rect.right - rect.left, rect.bottom - rect.top };
	}

	SIZE scaled_size(HWND handle, UINT dpi, LRESULT& answered)
	{
		SIZE size = { 0, 0 };
		answered = SendMessageW(handle, WM_GETDPISCALEDSIZE, dpi,
			reinterpret_cast<LPARAM>(&size));
		return size;
	}

	WindowOptions aware_options()
	{
		WindowOptions options = unclamped_hidden_options();
		options.client_size = labrador::Vector2I(320, 240);
		return options;
	}
}

TEST_CASE("a per-monitor-aware window gets the client size it asked for")
{
	PerMonitorAware aware;
	RecordingNotify notify;
	Window window(aware_options(), &notify);
	const HWND handle = hwnd(window);
	REQUIRE(AreDpiAwarenessContextsEqual(GetWindowDpiAwarenessContext(handle),
		DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2));

	const RECT client = client_of(handle);
	CHECK(client.right - client.left == 320);
	CHECK(client.bottom - client.top == 240);

	window.resize_client(labrador::Vector2I(400, 300));
	const RECT resized = client_of(handle);
	CHECK(resized.right - resized.left == 400);
	CHECK(resized.bottom - resized.top == 300);
}

TEST_CASE("native window display metadata matches its selected current mode and clears on close")
{
	RecordingNotify notify;
	Window window(hidden_options(), &notify);
	const labrador::WindowDisplayInfo info = window.display_info();
	const HMONITOR monitor = MonitorFromWindow(hwnd(window), MONITOR_DEFAULTTONEAREST);
	MONITORINFOEXW identity = {};
	identity.cbSize = sizeof(identity);
	DEVMODEW mode = {};
	mode.dmSize = sizeof(mode);
	std::string expected_id;
	std::optional<int> expected_refresh;
	if (monitor && GetMonitorInfoW(monitor, reinterpret_cast<MONITORINFO*>(&identity)))
	{
		expected_id = labrador::narrow(identity.szDevice);
		if (EnumDisplaySettingsExW(identity.szDevice, ENUM_CURRENT_SETTINGS, &mode, 0) &&
			(mode.dmFields & DM_DISPLAYFREQUENCY) != 0 && mode.dmDisplayFrequency > 1 &&
			mode.dmDisplayFrequency <= static_cast<DWORD>(std::numeric_limits<int>::max()))
		{
			expected_refresh = static_cast<int>(mode.dmDisplayFrequency);
		}
	}
	CHECK(info.monitor_id == expected_id);
	CHECK(info.nominal_refresh_hz == expected_refresh);
	MESSAGE("Selected native display: ", info.monitor_id, "; configured whole Hz: ",
		info.nominal_refresh_hz ? std::to_string(*info.nominal_refresh_hz) : "unknown",
		"; mode pixels: ", mode.dmPelsWidth, "x", mode.dmPelsHeight,
		"; nominal metadata only, not measured scan-out");
	window.close();
	CHECK(window.display_info().monitor_id.empty());
	CHECK_FALSE(window.display_info().nominal_refresh_hz.has_value());
	window.pump_until_quit();
}

TEST_CASE("WM_GETDPISCALEDSIZE answers the outer size that keeps the client")
{
	PerMonitorAware aware;
	RecordingNotify notify;
	Window window(aware_options(), &notify);
	const HWND handle = hwnd(window);

	for (const UINT dpi : { 120u, 144u, 192u })
	{
		CAPTURE(dpi);
		LRESULT answered = FALSE;
		const SIZE size = scaled_size(handle, dpi, answered);
		const SIZE expected = expected_extent(handle, dpi);
		CHECK(answered == TRUE);
		CHECK(size.cx == expected.cx);
		CHECK(size.cy == expected.cy);
	}

	// The frame grows with the DPI, so the answers are not the current size.
	LRESULT answered = FALSE;
	CHECK(scaled_size(handle, 192, answered).cy > window_extent(handle).cy);
}

TEST_CASE("WM_DPICHANGED applies the suggested rect")
{
	PerMonitorAware aware;
	RecordingNotify notify;
	Window window(aware_options(), &notify);
	const HWND handle = hwnd(window);
	notify.log.clear();

	const RECT suggested = { 40, 50, 40 + 500, 50 + 400 };
	SendMessageW(handle, WM_DPICHANGED, MAKEWPARAM(144, 144),
		reinterpret_cast<LPARAM>(&suggested));

	RECT now = {};
	GetWindowRect(handle, &now);
	CHECK(now.left == suggested.left);
	CHECK(now.top == suggested.top);
	CHECK(now.right == suggested.right);
	CHECK(now.bottom == suggested.bottom);

	const RECT client = client_of(handle);
	CHECK(notify.log == std::vector<std::string>{
		size_entry(client.right - client.left, client.bottom - client.top) });
	CHECK_FALSE(IsWindowVisible(handle));
}

TEST_CASE("a full-screen window answers its current size to a DPI change")
{
	// WS_POPUP has no frame, so keeping the client is keeping the window: a
	// monitor-sized window stays monitor-sized rather than being scaled.
	PerMonitorAware aware;
	RecordingNotify notify;
	Window window(aware_options(), &notify);
	const HWND handle = hwnd(window);
	window.enter_fullscreen();

	const SIZE current = window_extent(handle);
	for (const UINT dpi : { 120u, 144u, 192u })
	{
		CAPTURE(dpi);
		LRESULT answered = FALSE;
		const SIZE size = scaled_size(handle, dpi, answered);
		CHECK(answered == TRUE);
		CHECK(size.cx == current.cx);
		CHECK(size.cy == current.cy);
	}
}

TEST_CASE("a per-monitor v1 window keeps its client pixels through a DPI change")
{
	// v1 is never asked first and its frame is not scaled, so the rect it is
	// sent keeps its logical size; applying it would rescale the client.
	PerMonitorAware aware(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE);
	RecordingNotify notify;
	Window window(aware_options(), &notify);
	const HWND handle = hwnd(window);
	REQUIRE(AreDpiAwarenessContextsEqual(GetWindowDpiAwarenessContext(handle),
		DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE));

	const RECT client = client_of(handle);
	CHECK(client.right - client.left == 320);
	CHECK(client.bottom - client.top == 240);

	RECT before = {};
	GetWindowRect(handle, &before);
	notify.log.clear();

	const RECT suggested = { 40, 50, 40 + 500, 50 + 400 };
	SendMessageW(handle, WM_DPICHANGED, MAKEWPARAM(144, 144),
		reinterpret_cast<LPARAM>(&suggested));

	RECT now = {};
	GetWindowRect(handle, &now);
	CHECK(now.left == before.left);
	CHECK(now.top == before.top);
	CHECK(now.right == before.right);
	CHECK(now.bottom == before.bottom);
	CHECK(notify.log.empty());

	window.resize_client(labrador::Vector2I(400, 300));
	const RECT resized = client_of(handle);
	CHECK(resized.right - resized.left == 400);
	CHECK(resized.bottom - resized.top == 300);
}
