#pragma once

#include "engine/math/vector2i.h"

#include <Windows.h>

namespace labrador
{
	// Backend-private Win32 DPI, frame-extent and maximized placement helpers.
	Vector2I outer_size_for_client(const Vector2I& client_size, DWORD style,
		DWORD ex_style, UINT dpi);
	Vector2I outer_size_for_window(HWND window, const Vector2I& client_size);
	bool is_per_monitor_v2(HWND window);
	UINT frame_dpi(HWND window);
	RECT monitor_rect(HWND handle);
	int launcher_show_command();
	void prepare_maximized(HWND handle);
	LRESULT dpi_scaled_size(HWND window, WPARAM w_param, LPARAM l_param);
	LRESULT dpi_changed(HWND window, UINT message, WPARAM w_param,
		LPARAM l_param);
}
