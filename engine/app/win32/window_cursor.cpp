#include "engine/app/win32/window_cursor.h"

#include <stdexcept>

namespace labrador
{
	namespace
	{
		HCURSOR system_cursor(CursorShape shape)
		{
			LPCWSTR resource = nullptr;
			switch (shape)
			{
			case CursorShape::arrow: resource = IDC_ARROW; break;
			case CursorShape::hand: resource = IDC_HAND; break;
			case CursorShape::text: resource = IDC_IBEAM; break;
			case CursorShape::crosshair: resource = IDC_CROSS; break;
			case CursorShape::move: resource = IDC_SIZEALL; break;
			case CursorShape::not_allowed: resource = IDC_NO; break;
			}
			if (resource == nullptr)
			{
				throw std::invalid_argument("Window cursor shape is invalid.");
			}
			// LoadCursor's predefined handles are shared system resources.
			// They are borrowed for this window and must not be destroyed.
			HCURSOR const cursor = LoadCursorW(nullptr, resource);
			if (cursor == nullptr)
			{
				throw std::runtime_error("Could not load the requested system cursor shape.");
			}
			return cursor;
		}
	}

	void Win32WindowCursor::init(bool visible, bool confined,
		std::optional<CursorShape> shape)
	{
		this->hidden_ = !visible;
		this->confined_ = confined;
		this->shape_ = shape;
		this->cursor_ = system_cursor(shape.value_or(CursorShape::arrow));
	}

	void Win32WindowCursor::set_visible(HWND window, bool visible)
	{
		this->hidden_ = !visible;
		this->apply_shape(window);
	}

	void Win32WindowCursor::set_shape(HWND window,
		std::optional<CursorShape> shape)
	{
		HCURSOR const cursor = system_cursor(shape.value_or(CursorShape::arrow));
		this->shape_ = shape;
		this->cursor_ = cursor;
		this->apply_shape(window);
	}

	void Win32WindowCursor::set_confined(HWND window, bool confined,
		bool active, bool minimized, bool in_sizemove)
	{
		this->confined_ = confined;
		this->update_clip(window, active, minimized, in_sizemove);
	}

	void Win32WindowCursor::update_clip(HWND window, bool active,
		bool minimized, bool in_sizemove)
	{
		const bool wanted = this->confined_ && active &&
			!minimized && !in_sizemove &&
			IsWindowVisible(window) != FALSE;

		if (wanted)
		{
			// The client rect in screen pixels. ClipCursor takes the right and
			// bottom edges as exclusive, as GetClientRect gives them.
			RECT client = {};
			if (GetClientRect(window, &client) == FALSE)
			{
				this->release_clip();
				return;
			}
			MapWindowPoints(window, nullptr,
				reinterpret_cast<POINT*>(&client), 2);
			if (ClipCursor(&client) != FALSE)
			{
				this->clipping_ = true;
			}
		}
		else
		{
			this->release_clip();
		}
	}

	void Win32WindowCursor::release_clip()
	{
		if (this->clipping_)
		{
			ClipCursor(nullptr);
			this->clipping_ = false;
		}
	}

	void Win32WindowCursor::apply_shape(HWND window) const
	{
		POINT point;
		if (GetCursorPos(&point) == FALSE || WindowFromPoint(point) != window)
		{
			return;
		}
		if (SendMessageW(window, WM_NCHITTEST, 0,
			MAKELPARAM(point.x, point.y)) != HTCLIENT)
		{
			return;
		}
		SetCursor(this->hidden_ ? nullptr : this->cursor_);
	}

	LRESULT Win32WindowCursor::on_set_cursor(HWND window, UINT message,
		WPARAM w_param, LPARAM l_param) const
	{
		if (LOWORD(l_param) == HTCLIENT)
		{
			SetCursor(this->hidden_ ? nullptr : this->cursor_);
			return TRUE;
		}
		return DefWindowProcW(window, message, w_param, l_param);
	}
}
