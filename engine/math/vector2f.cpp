#include "engine/math/vector2f.h"

#include "engine/math/vector2i.h"
#include "engine/math/scalar.h"

#include <algorithm>
#include <cmath>

namespace labrador
{

	Vector2F::Vector2F(const Vector2I& vector)
	{
		this->x = static_cast<float>(vector.x);
		this->y = static_cast<float>(vector.y);
	}
	bool Vector2F::operator==(const Vector2F& other) const
	{
		return this->x == other.x && this->y == other.y;
	}
	bool Vector2F::operator!=(const Vector2F& other) const
	{
		return !(*this == other);
	}
	Vector2F& Vector2F::operator+=(const Vector2F& other)
	{
		this->x += other.x;
		this->y += other.y;
		return *this;
	}
	Vector2F& Vector2F::operator-=(const Vector2F& other)
	{
		this->x -= other.x;
		this->y -= other.y;
		return *this;
	}
	Vector2F& Vector2F::operator*=(const Vector2F& other)
	{
		this->x *= other.x;
		this->y *= other.y;
		return *this;
	}
	Vector2F& Vector2F::operator/=(const Vector2F& other)
	{
		this->x /= other.x;
		this->y /= other.y;
		return *this;
	}
	Vector2F& Vector2F::operator*=(float other)
	{
		this->x *= other;
		this->y *= other;
		return *this;
	}
	Vector2F& Vector2F::operator/=(float other)
	{
		this->x /= other;
		this->y /= other;
		return *this;
	}
	float Vector2F::length() const
	{
		const double vx = static_cast<double>(this->x);
		const double vy = static_cast<double>(this->y);
		return static_cast<float>(std::sqrt(vx * vx + vy * vy));
	}
	float Vector2F::length_squared() const
	{
		return this->x * this->x + this->y * this->y;
	}
	float Vector2F::dot(const Vector2F& other) const
	{
		return this->x * other.x + this->y * other.y;
	}
	Vector2F Vector2F::normalized() const
	{
		const double vx = static_cast<double>(this->x);
		const double vy = static_cast<double>(this->y);
		const double length = std::sqrt(vx * vx + vy * vy);
		if (length == 0.0)
		{
			return Vector2F::zero;
		}
		return Vector2F(
			static_cast<float>(vx / length),
			static_cast<float>(vy / length));
	}
	void Vector2F::normalize()
	{
		const double vx = static_cast<double>(this->x);
		const double vy = static_cast<double>(this->y);
		const double length = std::sqrt(vx * vx + vy * vy);
		if (length == 0.0)
		{
			this->x = 0.0f;
			this->y = 0.0f;
			return;
		}
		this->x = static_cast<float>(vx / length);
		this->y = static_cast<float>(vy / length);
	}
	float Vector2F::angle() const
	{
		return std::atan2(this->y, this->x);
	}
	float Vector2F::angle_between(const Vector2F& a, const Vector2F& b)
	{
		const double ax = static_cast<double>(a.x);
		const double ay = static_cast<double>(a.y);
		const double bx = static_cast<double>(b.x);
		const double by = static_cast<double>(b.y);
		const double lengths = std::sqrt(ax * ax + ay * ay) *
			std::sqrt(bx * bx + by * by);
		if (lengths == 0.0)
		{
			// A zero-length vector points nowhere, so there is no angle to
			// report. Zero is the same answer normalized() gives for the same
			// reason, and it beats dividing by nothing and returning NaN,
			// because NaN travels. Triangle::angle_0/1/2 feed
			// TriangleRightAxisAligned::right_angle_vertex, where every
			// are_equal(NaN, pi_over_2) is false, so right_angle_vertex answers
			// -1 and hypotenuse() throws "Triangle is not a right triangle" -
			// about a triangle that is one, two call levels from the actual
			// fault.
			return 0.0f;
		}

		// Mathematically this quotient is in [-1, 1]; computationally it is
		// not. Rounding in the dot product and in two square roots can put it
		// a few ulps outside, and acos of 1.0000001 is NaN - a domain error
		// produced by arithmetic that was never wrong by more than a rounding
		// step (11.1, p.428).
		const double dot = ax * bx + ay * by;
		const double ratio = dot / lengths;
		const double cosine = std::isnan(ratio) ? ratio
			: std::clamp(ratio, -1.0, 1.0);

		return static_cast<float>(std::acos(cosine));
	}
	Vector2F Vector2F::lerp(const Vector2F& a, const Vector2F& b, float t)
	{
		return Vector2F(labrador::lerp(a.x, b.x, t), labrador::lerp(a.y, b.y, t));
	}
	float Vector2F::distance(const Vector2F& a, const Vector2F& b)
	{
		const double dx = static_cast<double>(a.x) - b.x;
		const double dy = static_cast<double>(a.y) - b.y;
		return static_cast<float>(std::sqrt(dx * dx + dy * dy));
	}
	float Vector2F::distance_squared(const Vector2F& a, const Vector2F& b)
	{
		return (a.x - b.x) * (a.x - b.x) +
			(a.y - b.y) * (a.y - b.y);
	}
	float Vector2F::dot(const Vector2F& a, const Vector2F& b)
	{
		return a.x * b.x + a.y * b.y;
	}
	float Vector2F::cross(const Vector2F& a, const Vector2F& b)
	{
		return a.x * b.y - a.y * b.x;
	}
	Vector2F Vector2F::unit_vec_from_angle(float angle)
	{
		return Vector2F(std::cos(angle), std::sin(angle));
	}
	Vector2F Vector2F::rotate_vector(const Vector2F& vec, float angle)
	{
		const float cos_angle = std::cos(angle);
		const float sin_angle = std::sin(angle);

		return Vector2F(vec.x * cos_angle - vec.y * sin_angle,
			vec.x * sin_angle + vec.y * cos_angle);
	}
	Vector2F Vector2F::normal(const Vector2F& vec)
	{
		return Vector2F(-vec.y, vec.x);
	}

	// constinit: a definition the compiler rejects unless it can evaluate the
	// initialiser at compile time. The header says what went wrong without
	// it. The constructor is constexpr and the arguments are literals, so
	// none of these exists at all before main - there is no dynamic
	// initialisation for another translation unit to run ahead of.
	constinit const Vector2F Vector2F::zero = { 0.0f, 0.0f };
	constinit const Vector2F Vector2F::one = { 1.0f, 1.0f };
	constinit const Vector2F Vector2F::direction_right = { 1.0f, 0.0f };
	constinit const Vector2F Vector2F::direction_down = { 0.0f, 1.0f };
	constinit const Vector2F Vector2F::direction_left = { -1.0f, 0.0f };
	constinit const Vector2F Vector2F::direction_up = { 0.0f, -1.0f };
	// Written out rather than derived. (direction_up +
	// direction_right).normalized() is a function call and a square root, and neither is
	// a constant expression - std::sqrt is not constexpr here - so a diagonal
	// spelt that way would not pass constinit. Without constinit it would be
	// worse than a compile error: it would read the four cardinal constants
	// during dynamic initialisation, which is ordered within this file and
	// unordered across any other.
	//
	// The literal is the float nearest 1/sqrt(2), which is the value the
	// square root produced.
	namespace
	{
		constexpr float root_half = 0.70710678f;
	}
	constinit const Vector2F Vector2F::direction_up_right = { root_half, -root_half };
	constinit const Vector2F Vector2F::direction_down_right = { root_half, root_half };
	constinit const Vector2F Vector2F::direction_down_left = { -root_half, root_half };
	constinit const Vector2F Vector2F::direction_up_left = { -root_half, -root_half };


	Vector2F operator- (const Vector2F& a)
	{
		return Vector2F(-a.x, -a.y);
	}
	Vector2F operator+ (const Vector2F& a, const Vector2F& b)
	{
		return Vector2F(a.x + b.x, a.y + b.y);
	}
	Vector2F operator- (const Vector2F& a, const Vector2F& b)
	{
		return Vector2F(a.x - b.x, a.y - b.y);
	}
	Vector2F operator* (const Vector2F& a, const Vector2F& b)
	{
		return Vector2F(a.x * b.x, a.y * b.y);
	}
	Vector2F operator* (const Vector2F& a, float scale)
	{
		return Vector2F(a.x * scale, a.y * scale);
	}
	Vector2F operator/ (const Vector2F& a, const Vector2F& b)
	{
		return Vector2F(a.x / b.x, a.y / b.y);
	}
	Vector2F operator/ (const Vector2F& a, float scale)
	{
		return Vector2F(a.x / scale, a.y / scale);
	}
	Vector2F operator* (float scale, const Vector2F& a)
	{
		return Vector2F(a.x * scale, a.y * scale);
	}

}
