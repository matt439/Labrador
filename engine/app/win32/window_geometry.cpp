#include "engine/app/win32/window_geometry.h"

#include <stdexcept>

namespace labrador
{
	Vector2I outer_size_for_client(
		const Vector2I& client_size, DWORD style, DWORD ex_style, UINT dpi)
	{
		RECT rect = { 0, 0, static_cast<LONG>(client_size.x),
			static_cast<LONG>(client_size.y) };

		// FALSE: no menu bar. This engine's window never has one, and a menu
		// would change the answer by its height.
		if (AdjustWindowRectExForDpi(&rect, style, FALSE, ex_style, dpi) == 0)
		{
			return client_size;
		}

		return Vector2I(static_cast<int>(rect.right - rect.left),
			static_cast<int>(rect.bottom - rect.top));
	}

	bool is_per_monitor_v2(HWND window)
	{
		return AreDpiAwarenessContextsEqual(
			GetWindowDpiAwarenessContext(window),
			DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) != FALSE;
	}

	UINT frame_dpi(HWND window)
	{
		return is_per_monitor_v2(window)
			? GetDpiForWindow(window) : GetDpiForSystem();
	}

	Vector2I outer_size_for_window(HWND window, const Vector2I& client_size)
	{
		return outer_size_for_client(client_size,
			static_cast<DWORD>(GetWindowLongPtrW(window, GWL_STYLE)),
			static_cast<DWORD>(GetWindowLongPtrW(window, GWL_EXSTYLE)),
			frame_dpi(window));
	}

	RECT monitor_rect(HWND handle)
	{
		MONITORINFO info = {};
		info.cbSize = sizeof(MONITORINFO);
		if (GetMonitorInfoW(MonitorFromWindow(handle,
			MONITOR_DEFAULTTONEAREST), &info) == 0)
		{
			throw std::runtime_error(
				"Could not read the size of the window's monitor.");
		}
		return info.rcMonitor;
	}

	int launcher_show_command()
	{
		STARTUPINFOW startup = {};
		startup.cb = sizeof(STARTUPINFOW);
		GetStartupInfoW(&startup);
		return (startup.dwFlags & STARTF_USESHOWWINDOW) != 0 ?
			startup.wShowWindow : SW_SHOWDEFAULT;
	}

	void prepare_maximized(HWND handle)
	{
		MONITORINFO monitor = {};
		monitor.cbSize = sizeof(MONITORINFO);
		WINDOWPLACEMENT placement = {};
		placement.length = sizeof(WINDOWPLACEMENT);
		if (GetMonitorInfoW(MonitorFromWindow(handle,
			MONITOR_DEFAULTTONEAREST), &monitor) == FALSE ||
			GetWindowPlacement(handle, &placement) == FALSE)
		{
			throw std::runtime_error("Could not prepare maximized window placement.");
		}
		const UINT dpi = frame_dpi(handle);
		const int border_x = GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) +
			GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
		const int border_y = GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) +
			GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi);
		SetWindowLongPtrW(handle, GWL_STYLE,
			GetWindowLongPtrW(handle, GWL_STYLE) | WS_MAXIMIZE);
		if (SetWindowPos(handle, nullptr, monitor.rcWork.left - border_x,
			monitor.rcWork.top - border_y,
			monitor.rcWork.right - monitor.rcWork.left + 2 * border_x,
			monitor.rcWork.bottom - monitor.rcWork.top + 2 * border_y,
			SWP_NOACTIVATE | SWP_NOZORDER | SWP_FRAMECHANGED) == FALSE)
		{
			throw std::runtime_error("Could not size the hidden maximized window.");
		}
		placement.showCmd = SW_HIDE;
		if (SetWindowPlacement(handle, &placement) == FALSE)
		{
			throw std::runtime_error("Could not retain the window's restore placement.");
		}
	}

	LRESULT dpi_scaled_size(HWND window, WPARAM w_param, LPARAM l_param)
	{
		if (!l_param || IsIconic(window))
		{
			return FALSE;
		}

		RECT client = {};
		if (GetClientRect(window, &client) == FALSE)
		{
			return FALSE;
		}
		const Vector2I outer = outer_size_for_client(
			Vector2I(client.right - client.left,
				client.bottom - client.top),
			static_cast<DWORD>(GetWindowLongPtrW(window, GWL_STYLE)),
			static_cast<DWORD>(GetWindowLongPtrW(window, GWL_EXSTYLE)),
			LOWORD(w_param));
		SIZE* const size = reinterpret_cast<SIZE*>(l_param);
		size->cx = outer.x;
		size->cy = outer.y;
		return TRUE;
	}

	LRESULT dpi_changed(HWND window, UINT message, WPARAM w_param,
		LPARAM l_param)
	{
		if (!is_per_monitor_v2(window))
		{
			return DefWindowProcW(window, message, w_param, l_param);
		}
		if (l_param)
		{
			const RECT* const suggested = reinterpret_cast<const RECT*>(l_param);
			SetWindowPos(window, nullptr, suggested->left, suggested->top,
				suggested->right - suggested->left,
				suggested->bottom - suggested->top,
				SWP_NOZORDER | SWP_NOACTIVATE);
		}
		return 0;
	}
}
