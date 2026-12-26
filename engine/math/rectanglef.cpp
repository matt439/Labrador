#include "engine/math/rectanglef.h"

#include "engine/math/ericson_math.h"

#include <algorithm>
#include <cmath>
#include <span>

namespace labrador
{

	RectangleF::RectangleF(const Vector2F& position,
		const Vector2F& size)
	{
		this->x = position.x;
		this->y = position.y;
		this->width = size.x;
		this->height = size.y;
	}
	RectangleF RectangleF::from_center(const Vector2F& center,
		float half_width, float half_height)
	{
		return RectangleF(
			center.x - half_width,
			center.y - half_height,
			half_width * 2.0f,
			half_height * 2.0f);
	}
	RectangleF RectangleF::bounding_box() const
	{
		return *this;
	}
	ShapeType RectangleF::shape_type() const
	{
		return ShapeType::rectangle;
	}
	Vector2F RectangleF::center() const
	{
		return Vector2F(this->x + this->width / 2.0f,
					this->y + this->height / 2.0f);
	}
	Vector2F RectangleF::position() const
	{
		return Vector2F(this->x, this->y);
	}
	Vector2F RectangleF::size() const
	{
		return Vector2F(this->width, this->height);
	}
	float RectangleF::left() const
	{
		return this->x;
	}
	float RectangleF::right() const
	{
		return this->x + this->width;
	}
	float RectangleF::top() const
	{
		return this->y;
	}
	float RectangleF::bottom() const
	{
		return this->y + this->height;
	}
	Vector2F RectangleF::top_left() const
	{
		return Vector2F(this->x, this->y);
	}
	Vector2F RectangleF::bottom_right() const
	{
		return Vector2F(this->x + this->width, this->y + this->height);
	}
	Vector2F RectangleF::top_right() const
	{
		return Vector2F(this->x + this->width, this->y);
	}
	Vector2F RectangleF::bottom_left() const
	{
		return Vector2F(this->x, this->y + this->height);
	}
	Segment RectangleF::top_edge() const
	{
		return Segment(this->top_left(), this->top_right());
	}
	Segment RectangleF::bottom_edge() const
	{
		return Segment(this->bottom_left(), this->bottom_right());
	}
	Segment RectangleF::left_edge() const
	{
		return Segment(this->top_left(), this->bottom_left());
	}
	Segment RectangleF::right_edge() const
	{
		return Segment(this->top_right(), this->bottom_right());
	}
	std::array<Segment, 4> RectangleF::edges() const
	{
		return
		{
			this->top_edge(),
			this->bottom_edge(),
			this->left_edge(),
			this->right_edge()
		};
	}
	bool RectangleF::operator==(const RectangleF& other) const
	{
		return this->x == other.x &&
			this->y == other.y &&
			this->width == other.width &&
			this->height == other.height;
	}
	bool RectangleF::operator!=(const RectangleF& other) const
	{
		return !(*this == other);
	}
	bool RectangleF::contains(const RectangleF& other) const
	{
		if (!std::isfinite(this->x) || !std::isfinite(this->y) ||
			!std::isfinite(this->width) || !std::isfinite(this->height) ||
			!std::isfinite(other.x) || !std::isfinite(other.y) ||
			!std::isfinite(other.width) || !std::isfinite(other.height) ||
			this->width < 0.0f || this->height < 0.0f ||
			other.width < 0.0f || other.height < 0.0f)
		{
			return false;
		}
		const double this_left = static_cast<double>(this->x);
		const double this_top = static_cast<double>(this->y);
		const double other_left = static_cast<double>(other.x);
		const double other_top = static_cast<double>(other.y);
		return other_left >= this_left &&
			other_left + static_cast<double>(other.width) <=
				this_left + static_cast<double>(this->width) &&
			other_top >= this_top &&
			other_top + static_cast<double>(other.height) <=
				this_top + static_cast<double>(this->height);
	}
	bool RectangleF::intersects(const RectangleF& other) const
	{
		return test_AABB_AABB(*this, other);
	}
	void RectangleF::inflate(float horizontal_amount, float vertical_amount)
	{
		if (!std::isfinite(horizontal_amount) || !std::isfinite(vertical_amount) ||
			horizontal_amount < 0.0f || vertical_amount < 0.0f)
		{
			return;
		}
		this->x -= horizontal_amount;
		this->y -= vertical_amount;
		this->width += horizontal_amount * 2.0f;
		this->height += vertical_amount * 2.0f;
	}
	void RectangleF::inflate(const Vector2F& amount)
	{
		this->inflate(amount.x, amount.y);
	}
	void RectangleF::inflate(float amount)
	{
		this->inflate(amount, amount);
	}
	void RectangleF::offset(float horizontal_amount, float vertical_amount)
	{
		this->x += horizontal_amount;
		this->y += vertical_amount;
	}
	void RectangleF::offset(const Vector2F& amount)
	{
		this->x += amount.x;
		this->y += amount.y;
	}
	void RectangleF::scale(float horizontal_amount, float vertical_amount)
	{
		this->width *= horizontal_amount;
		this->height *= vertical_amount;
	}
	void RectangleF::scale(const Vector2F& amount)
	{
		this->width *= amount.x;
		this->height *= amount.y;
	}
	void RectangleF::set_position(const Vector2F& position)
	{
		this->x = position.x;
		this->y = position.y;
	}
	void RectangleF::set_position(float new_x, float new_y)
	{
		this->x = new_x;
		this->y = new_y;
	}
	void RectangleF::set_position_at_center(const Vector2F& position)
	{
		this->x = position.x - this->width / 2.0f;
		this->y = position.y - this->height / 2.0f;
	}
	void RectangleF::set_position_at_center(float new_x, float new_y)
	{
		this->x = new_x - this->width / 2.0f;
		this->y = new_y - this->height / 2.0f;
	}
	void RectangleF::set_size(const Vector2F& size)
	{
		this->width = size.x;
		this->height = size.y;
	}
	void RectangleF::set_size(float new_width, float new_height)
	{
		this->width = new_width;
		this->height = new_height;
	}
	void RectangleF::set_width(float new_width)
	{
		this->width = new_width;
	}
	void RectangleF::set_height(float new_height)
	{
		this->height = new_height;
	}
	RectangleF RectangleF::bounding_box_of(std::span<const Point2F> points)
	{
		if (points.empty())
		{
			return RectangleF::zero;
		}

		float min_x = points[0].x;
		float max_x = points[0].x;
		float min_y = points[0].y;
		float max_y = points[0].y;

		for (size_t i = 1; i < points.size(); i++)
		{
			min_x = std::min(min_x, points[i].x);
			max_x = std::max(max_x, points[i].x);
			min_y = std::min(min_y, points[i].y);
			max_y = std::max(max_y, points[i].y);
		}

		return RectangleF(min_x, min_y, max_x - min_x, max_y - min_y);
	}
	RectangleF RectangleF::union_of(const RectangleF& a, const RectangleF& b)
	{
		float x1 = std::min(a.x, b.x);
		float x2 = std::max(a.x + a.width, b.x + b.width);
		float y1 = std::min(a.y, b.y);
		float y2 = std::max(a.y + a.height, b.y + b.height);
		return RectangleF(x1, y1, x2 - x1, y2 - y1);
	}
	constinit const RectangleF RectangleF::zero = { 0.0f, 0.0f, 0.0f, 0.0f };

}
