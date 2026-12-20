#pragma once

#include "engine/app/window.h"

#include <optional>

namespace labrador
{
	// Backend-private owner for the canvas CSS cursor lease. Every mutation
	// checks the owner pointer so destroying an older Window never clobbers a
	// newer Window's cursor state.
	class WebCanvasCursor
	{
	public:
		void track(void* owner, bool visible,
			std::optional<CursorShape> shape);
		void release(void* owner);
		void set_visible(void* owner, bool visible);
		void set_shape(void* owner, std::optional<CursorShape> shape);
		std::optional<CursorShape> shape() const { return this->shape_; }

	private:
		bool visible_ = true;
		std::optional<CursorShape> shape_;
	};
}
