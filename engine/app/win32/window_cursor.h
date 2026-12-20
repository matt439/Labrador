#pragma once

#include "engine/app/window.h"

#include <Windows.h>

#include <optional>

namespace labrador
{
	// Backend-private owner for Win32 cursor shape, visibility and confinement
	// clipping state. `cursor_` is a shared system handle borrowed from
	// LoadCursorW and must never be destroyed.
	class Win32WindowCursor
	{
	public:
		void init(bool visible, bool confined,
			std::optional<CursorShape> shape);
		void set_visible(HWND window, bool visible);
		void set_shape(HWND window, std::optional<CursorShape> shape);
		std::optional<CursorShape> shape() const { return this->shape_; }
		void set_confined(HWND window, bool confined, bool active,
			bool minimized, bool in_sizemove);

		void update_clip(HWND window, bool active, bool minimized,
			bool in_sizemove);
		void release_clip();
		void apply_shape(HWND window) const;
		LRESULT on_set_cursor(HWND window, UINT message, WPARAM w_param,
			LPARAM l_param) const;

	private:
		bool hidden_ = false;
		bool confined_ = false;
		std::optional<CursorShape> shape_;
		HCURSOR cursor_ = nullptr;
		bool clipping_ = false;
	};
}
