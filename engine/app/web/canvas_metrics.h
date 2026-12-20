#pragma once

#include "engine/math/vector2i.h"

namespace labrador
{
	// Backend-private owner for canvas drawing-buffer sizing, device-pixel-box
	// observation and CSS-to-buffer pointer conversion. Observer teardown
	// checks the owning Window::Impl pointer.
	class WebCanvasMetrics
	{
	public:
		void init(const char* canvas_target, const Vector2I& client_size,
			int min_width, int min_height);
		void observe(void* owner) const;
		void unobserve(void* owner) const;
		bool measure(const char* canvas_target);

		Vector2I client_position(double client_x, double client_y) const;
		bool inside(const Vector2I& position) const;

		int buffer_width() const { return this->buffer_width_; }
		int buffer_height() const { return this->buffer_height_; }

	private:
		int min_width_ = 0;
		int min_height_ = 0;
		int buffer_width_ = 0;
		int buffer_height_ = 0;
		double css_width_ = 0.0;
		double css_height_ = 0.0;
	};
}
