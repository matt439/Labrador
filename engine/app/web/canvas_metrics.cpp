#include "engine/app/web/canvas_metrics.h"

#include "engine/app/web/dom_events.h"

#include <emscripten/emscripten.h>
#include <emscripten/html5.h>

#include <algorithm>
#include <cmath>

EM_JS_DEPS(labrador_canvas_metrics, "$specialHTMLTargets");

// The canvas's corner in the page's CSS pixels, from one
// getBoundingClientRect.
EM_JS(double, labrador_measure_canvas_left, (), {
	const rect = specialHTMLTargets["!canvas"].getBoundingClientRect();
	Module.labradorCanvasTop = rect.top;
	return rect.left;
});

EM_JS(double, labrador_measured_canvas_top, (), {
	return Module.labradorCanvasTop;
});

// The canvas's box in whole device pixels, as the browser snaps it to the
// screen: a ResizeObserver's device-pixel-content-box. Owner checks prevent a
// replaced window's teardown or stale observer from clobbering a newer one.
EM_JS(void, labrador_observe_device_box, (void* owner, int on), {
	const previous = Module.labradorDeviceBoxObserver;
	if (!on) {
		if (!previous || (owner && previous.owner !== owner)) {
			return;
		}
		previous.observer.disconnect();
		Module.labradorDeviceBoxObserver = null;
		Module.labradorDeviceBox = null;
		return;
	}
	if (previous) {
		previous.observer.disconnect();
		Module.labradorDeviceBoxObserver = null;
	}
	Module.labradorDeviceBox = null;
	if (typeof ResizeObserver === "undefined") {
		return;
	}
	const observer = new ResizeObserver((entries) => {
		if (Module.labradorDeviceBoxObserver?.owner !== owner) {
			return;
		}
		const sizes = entries[entries.length - 1].devicePixelContentBoxSize;
		Module.labradorDeviceBox = sizes && sizes[0] ?
			{ width: sizes[0].inlineSize, height: sizes[0].blockSize } : null;
	});
	try {
		observer.observe(specialHTMLTargets["!canvas"],
			{ box: "device-pixel-content-box" });
	} catch (error) {
		return;
	}
	Module.labradorDeviceBoxObserver = { owner, observer };
});

EM_JS(int, labrador_device_box_width, (), {
	return Module.labradorDeviceBox ? Module.labradorDeviceBox.width : 0;
});

EM_JS(int, labrador_device_box_height, (), {
	return Module.labradorDeviceBox ? Module.labradorDeviceBox.height : 0;
});

namespace labrador
{
	namespace
	{
		int device_extent(double exact, int observed)
		{
			if (observed > 0 && std::fabs(observed - exact) < 1.0)
			{
				return observed;
			}
			return static_cast<int>(std::lround(exact));
		}
	}

	void WebCanvasMetrics::init(const char* canvas_target,
		const Vector2I& client_size, int min_width, int min_height)
	{
		this->min_width_ = min_width;
		this->min_height_ = min_height;
		this->buffer_width_ = std::max(client_size.x, this->min_width_);
		this->buffer_height_ = std::max(client_size.y, this->min_height_);
		emscripten_set_canvas_element_size(canvas_target, this->buffer_width_,
			this->buffer_height_);
	}

	void WebCanvasMetrics::observe(void* owner) const
	{
		labrador_observe_device_box(owner, 1);
	}

	void WebCanvasMetrics::unobserve(void* owner) const
	{
		labrador_observe_device_box(owner, 0);
	}

	bool WebCanvasMetrics::measure(const char* canvas_target)
	{
		double width = 0.0;
		double height = 0.0;
		if (emscripten_get_element_css_size(canvas_target, &width, &height) !=
			EMSCRIPTEN_RESULT_SUCCESS || width <= 0.0 || height <= 0.0)
		{
			this->css_width_ = 0.0;
			this->css_height_ = 0.0;
			return false;
		}
		this->css_width_ = width;
		this->css_height_ = height;

		const double ratio = emscripten_get_device_pixel_ratio();
		const int device_width = std::max(this->min_width_,
			device_extent(width * ratio, labrador_device_box_width()));
		const int device_height = std::max(this->min_height_,
			device_extent(height * ratio, labrador_device_box_height()));

		if (device_width == this->buffer_width_ &&
			device_height == this->buffer_height_)
		{
			return false;
		}

		this->buffer_width_ = device_width;
		this->buffer_height_ = device_height;
		emscripten_set_canvas_element_size(canvas_target, device_width,
			device_height);
		return true;
	}

	Vector2I WebCanvasMetrics::client_position(double client_x,
		double client_y) const
	{
		const double scale_x = this->css_width_ > 0.0 ?
			this->buffer_width_ / this->css_width_ : 1.0;
		const double scale_y = this->css_height_ > 0.0 ?
			this->buffer_height_ / this->css_height_ : 1.0;
		const double left = labrador_measure_canvas_left();
		const double top = labrador_measured_canvas_top();
		return client_pixels(client_x - left, client_y - top,
			scale_x, scale_y);
	}

	bool WebCanvasMetrics::inside(const Vector2I& position) const
	{
		if (this->css_width_ <= 0.0 || this->css_height_ <= 0.0)
		{
			return false;
		}
		return position.x >= 0 && position.y >= 0 &&
			position.x < this->buffer_width_ &&
			position.y < this->buffer_height_;
	}
}
