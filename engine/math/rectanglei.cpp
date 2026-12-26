#include "engine/math/rectanglei.h"

#include "engine/math/vector2f.h"
#include "engine/math/rectanglef.h"

#include <cstdint>
#include <limits>
#include <stdexcept>

namespace labrador
{
	namespace
	{
		int checked_edge(int origin, int extent)
		{
			const int64_t sum =
				static_cast<int64_t>(origin) + static_cast<int64_t>(extent);
			if (sum < static_cast<int64_t>(std::numeric_limits<int>::min()) ||
				sum > static_cast<int64_t>(std::numeric_limits<int>::max()))
			{
				throw std::overflow_error("RectangleI edge is outside the int range");
			}
			return static_cast<int>(sum);
		}
	}

	RectangleI::RectangleI(const Vector2I& position,
		const Vector2I& size)
	{
		this->x = position.x;
		this->y = position.y;
		this->width = size.x;
		this->height = size.y;
	}
	RectangleI::RectangleI(const Vector2F& position, const Vector2F& size)
		: RectangleI(Vector2I(position), Vector2I(size))
	{
	}
	RectangleI::RectangleI(const RectangleF& rectangle)
		: RectangleI(Vector2F(rectangle.x, rectangle.y),
			Vector2F(rectangle.width, rectangle.height))
	{
	}
	int RectangleI::left() const
	{
		return this->x;
	}
	int RectangleI::top() const
	{
		return this->y;
	}
	int RectangleI::right() const
	{
		return checked_edge(this->x, this->width);
	}
	int RectangleI::bottom() const
	{
		return checked_edge(this->y, this->height);
	}
	Vector2I RectangleI::position() const
	{
		return Vector2I(this->x, this->y);
	}
	Vector2I RectangleI::size() const
	{
		return Vector2I(this->width, this->height);
	}
	Vector2I RectangleI::top_left() const
	{
		return Vector2I(this->x, this->y);
	}
	Vector2I RectangleI::bottom_right() const
	{
		return Vector2I(
			checked_edge(this->x, this->width),
			checked_edge(this->y, this->height));
	}
	bool RectangleI::operator==(const RectangleI& other) const
	{
		return this->x == other.x &&
			this->y == other.y &&
			this->width == other.width &&
			this->height == other.height;
	}
	bool RectangleI::operator!=(const RectangleI& other) const
	{
		return !(*this == other);
	}
	bool RectangleI::contains(const Vector2I& point) const
	{
		if (this->width < 0 || this->height < 0)
		{
			return false;
		}
		const int64_t left_edge = static_cast<int64_t>(this->x);
		const int64_t top_edge = static_cast<int64_t>(this->y);
		const int64_t right_edge = left_edge + static_cast<int64_t>(this->width);
		const int64_t bottom_edge = top_edge + static_cast<int64_t>(this->height);
		const int64_t px = static_cast<int64_t>(point.x);
		const int64_t py = static_cast<int64_t>(point.y);
		return px >= left_edge && px <= right_edge &&
			py >= top_edge && py <= bottom_edge;
	}
	bool RectangleI::contains(const RectangleI& other) const
	{
		if (this->width < 0 || this->height < 0 ||
			other.width < 0 || other.height < 0)
		{
			return false;
		}
		const int64_t this_left = static_cast<int64_t>(this->x);
		const int64_t this_top = static_cast<int64_t>(this->y);
		const int64_t this_right = this_left + static_cast<int64_t>(this->width);
		const int64_t this_bottom = this_top + static_cast<int64_t>(this->height);
		const int64_t other_left = static_cast<int64_t>(other.x);
		const int64_t other_top = static_cast<int64_t>(other.y);
		const int64_t other_right = other_left + static_cast<int64_t>(other.width);
		const int64_t other_bottom = other_top + static_cast<int64_t>(other.height);
		return other_left >= this_left && other_right <= this_right &&
			other_top >= this_top && other_bottom <= this_bottom;
	}
	void RectangleI::offset(int horizontal_amount, int vertical_amount)
	{
		this->x += horizontal_amount;
		this->y += vertical_amount;
	}
	void RectangleI::offset(const Vector2I& amount)
	{
		this->x += amount.x;
		this->y += amount.y;
	}
	void RectangleI::set_position(const Vector2I& position)
	{
		this->x = position.x;
		this->y = position.y;
	}
	void RectangleI::set_size(const Vector2I& size)
	{
		this->width = size.x;
		this->height = size.y;
	}
	constinit const RectangleI RectangleI::zero = { 0, 0, 0, 0 };

}
