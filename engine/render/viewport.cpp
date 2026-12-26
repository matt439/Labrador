#include "engine/render/viewport.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace labrador
{
	Viewport::Viewport(float x, float y, float width, float height,
		float min_depth, float max_depth) :
		x(x), y(y), width(width), height(height),
		min_depth(min_depth), max_depth(max_depth)
	{

	}
	Viewport::Viewport(const RectangleF& rectangle,
		float min_depth, float max_depth)
	{
		this->x = rectangle.x;
		this->y = rectangle.y;
		this->width = rectangle.width;
		this->height = rectangle.height;
		this->min_depth = min_depth;
		this->max_depth = max_depth;
	}
	Viewport::Viewport(const RectangleI& rectangle,
		float min_depth, float max_depth)
	{
		this->x = static_cast<float>(rectangle.x);
		this->y = static_cast<float>(rectangle.y);
		this->width = static_cast<float>(rectangle.width);
		this->height = static_cast<float>(rectangle.height);
		this->min_depth = min_depth;
		this->max_depth = max_depth;
	}
	RectangleF Viewport::rectangle() const
	{
		return RectangleF(this->x, this->y, this->width, this->height);
	}
	Vector2F Viewport::position() const
	{
		return Vector2F(this->x, this->y);
	}
	Vector2F Viewport::size() const
	{
		return Vector2F(this->width, this->height);
	}
	RectangleI Viewport::pixel_rect() const
	{
		if (!std::isfinite(this->x) || !std::isfinite(this->y) ||
			!std::isfinite(this->width) || !std::isfinite(this->height))
		{
			throw std::invalid_argument(
				"Viewport::pixel_rect requires finite coordinates and extents.");
		}
		const double raw_left = std::trunc(static_cast<double>(this->x));
		const double raw_top = std::trunc(static_cast<double>(this->y));
		const double raw_right = std::trunc(
			static_cast<double>(this->x) + static_cast<double>(this->width));
		const double raw_bottom = std::trunc(
			static_cast<double>(this->y) + static_cast<double>(this->height));
		const double raw_width = raw_right - raw_left;
		const double raw_height = raw_bottom - raw_top;
		const double min_int = static_cast<double>(std::numeric_limits<int>::min());
		const double max_int = static_cast<double>(std::numeric_limits<int>::max());
		if (raw_left < min_int || raw_left > max_int ||
			raw_top < min_int || raw_top > max_int ||
			raw_width < min_int || raw_width > max_int ||
			raw_height < min_int || raw_height > max_int)
		{
			throw std::out_of_range(
				"Viewport::pixel_rect coordinate or extent is outside the int range.");
		}

		return RectangleI(
			static_cast<int>(raw_left),
			static_cast<int>(raw_top),
			std::max(0, static_cast<int>(raw_width)),
			std::max(0, static_cast<int>(raw_height)));
	}
	Viewport& Viewport::operator=(const RectangleF& rectangle)
	{
		this->x = rectangle.x;
		this->y = rectangle.y;
		this->width = rectangle.width;
		this->height = rectangle.height;
		return *this;
	}
	Viewport& Viewport::operator=(const RectangleI& rectangle)
	{
		this->x = static_cast<float>(rectangle.x);
		this->y = static_cast<float>(rectangle.y);
		this->width = static_cast<float>(rectangle.width);
		this->height = static_cast<float>(rectangle.height);
		return *this;
	}
	bool Viewport::operator==(const Viewport& other) const
	{
		return this->x == other.x &&
			this->y == other.y &&
			this->width == other.width &&
			this->height == other.height &&
			this->min_depth == other.min_depth &&
			this->max_depth == other.max_depth;
	}
	bool Viewport::operator!=(const Viewport& other) const
	{
		return !(*this == other);
	}
}
