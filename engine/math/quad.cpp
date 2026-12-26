#include "engine/math/quad.h"

#include "engine/math/rectanglef.h"
#include "engine/math/rectangle_rotated.h"
#include "engine/math/inflate.h"
#include "engine/math/ericson_math.h"

#include <array>
#include <cmath>
#include <stdexcept>

namespace labrador
{

	Quad::Quad(const Vector2F& point_0,
		const Vector2F& point_1,
		const Vector2F& point_2,
		const Vector2F& point_3)
	{
		this->points_[0] = point_0;
		this->points_[1] = point_1;
		this->points_[2] = point_2;
		this->points_[3] = point_3;

		if (!this->is_valid())
		{
			throw std::invalid_argument("Quad is not valid");
		}
	}

	Quad::Quad(const RectangleF& rectangle)
	{
		this->points_[0] = Vector2F(rectangle.x, rectangle.y);
		this->points_[1] = Vector2F(rectangle.x + rectangle.width, rectangle.y);
		this->points_[2] = Vector2F(rectangle.x + rectangle.width, rectangle.y + rectangle.height);
		this->points_[3] = Vector2F(rectangle.x, rectangle.y + rectangle.height);

		if (!this->is_valid())
		{
			throw std::invalid_argument("Quad is not valid");
		}
	}

	// RectangleRotated::quad() builds through the validating constructor,
	// so the copy needs no second check.
	Quad::Quad(const RectangleRotated& rectangle) :
		Quad(rectangle.quad())
	{
	}

	RectangleF Quad::bounding_box() const
	{
		return RectangleF::bounding_box_of(this->points_);
	}

	ShapeType Quad::shape_type() const
	{
		return ShapeType::quad;
	}

	void Quad::offset(const Vector2F& offset)
	{
		this->points_[0] += offset;
		this->points_[1] += offset;
		this->points_[2] += offset;
		this->points_[3] += offset;
	}

	void Quad::inflate(float amount)
	{
		detail::inflate_convex_polygon(this->points_.data(), 4, amount);
	}

	bool Quad::is_valid() const
	{
		// Convex, which is a stronger claim than the edges not crossing.
		//
		// Both consumers need convexity and neither needs simplicity: the
		// narrow phase runs the separating-axis theorem, which is only a
		// decision procedure for convex shapes, and triangles() splits on a
		// diagonal that lies outside a concave quad. A dart - four points with
		// one pushed back through the opposite diagonal - has no two edges
		// crossing, so an edge-crossing test would accept it and the narrow
		// phase would give it a confident wrong manifold.
		//
		// A quad is convex exactly when its diagonals properly cross
		// (Ericson, 3.7.1): each diagonal must have the other's endpoints
		// strictly on opposite sides of it. Four signed areas, no allocation.
		//
		// Strictness is what rejects the degenerate cases - three collinear
		// points, or a repeated vertex, put a zero on one side and a zero is
		// not strictly opposite anything.
		//
		// It also does not depend on segments_intersect excluding its
		// endpoints: adjacent edges share a vertex, so an edge-crossing test
		// would make every Quad throw if that boundary were ever closed.
		const Point2F& a = this->points_[0];
		const Point2F& b = this->points_[1];
		const Point2F& c = this->points_[2];
		const Point2F& d = this->points_[3];

		for (const Point2F& point : this->points_)
		{
			if (!std::isfinite(point.x) || !std::isfinite(point.y))
			{
				return false;
			}
		}

		const auto cross_double = [](const Point2F& from, const Point2F& to,
			const Point2F& target) -> double
		{
			return (static_cast<double>(to.x) - from.x) *
				(static_cast<double>(target.y) - from.y) -
				(static_cast<double>(to.y) - from.y) *
				(static_cast<double>(target.x) - from.x);
		};
		const auto opposite_sides_double = [](double lhs, double rhs) -> bool
		{
			return std::isfinite(lhs) && std::isfinite(rhs) &&
				((lhs > 0.0 && rhs < 0.0) || (lhs < 0.0 && rhs > 0.0));
		};

		// a and c on opposite sides of diagonal bd
		if (!opposite_sides_double(cross_double(b, d, a), cross_double(b, d, c)))
		{
			return false;
		}

		// b and d on opposite sides of diagonal ac
		return opposite_sides_double(cross_double(a, c, b), cross_double(a, c, d));
	}

	const Point2F& Quad::point_0() const
	{
		return this->points_[0];
	}

	const Point2F& Quad::point_1() const
	{
		return this->points_[1];
	}

	const Point2F& Quad::point_2() const
	{
		return this->points_[2];
	}

	const Point2F& Quad::point_3() const
	{
		return this->points_[3];
	}

	// Each setter puts the point back if the result is not a valid quad, so a
	// rejected argument leaves the shape exactly as it was, as
	// RectangleRotated's setters do. Assigning and throwing afterwards would be
	// worse here than there, because is_valid() is a convexity test over all
	// four points: a quad left holding a refused point would be rejected by
	// every later setter too, and could not be repaired through its own API.
	void Quad::set_point_0(const Point2F& point)
	{
		const Point2F previous = this->points_[0];
		this->points_[0] = point;

		if (!this->is_valid())
		{
			this->points_[0] = previous;
			throw std::invalid_argument("Quad is not valid");
		}
	}

	void Quad::set_point_1(const Point2F& point)
	{
		const Point2F previous = this->points_[1];
		this->points_[1] = point;

		if (!this->is_valid())
		{
			this->points_[1] = previous;
			throw std::invalid_argument("Quad is not valid");
		}
	}

	void Quad::set_point_2(const Point2F& point)
	{
		const Point2F previous = this->points_[2];
		this->points_[2] = point;

		if (!this->is_valid())
		{
			this->points_[2] = previous;
			throw std::invalid_argument("Quad is not valid");
		}
	}

	void Quad::set_point_3(const Point2F& point)
	{
		const Point2F previous = this->points_[3];
		this->points_[3] = point;

		if (!this->is_valid())
		{
			this->points_[3] = previous;
			throw std::invalid_argument("Quad is not valid");
		}
	}

	const std::array<Point2F, 4>& Quad::points() const
	{
		return this->points_;
	}

	Segment Quad::edge_0() const
	{
		return Segment(this->points_[0], this->points_[1]);
	}

	Segment Quad::edge_1() const
	{
		return Segment(this->points_[1], this->points_[2]);
	}

	Segment Quad::edge_2() const
	{
		return Segment(this->points_[2], this->points_[3]);
	}

	Segment Quad::edge_3() const
	{
		return Segment(this->points_[3], this->points_[0]);
	}

	std::array<Segment, 4> Quad::edges() const
	{
		return
		{
			this->edge_0(),
			this->edge_1(),
			this->edge_2(),
			this->edge_3()
		};
	}

	Triangle Quad::triangle_0() const
	{
		return Triangle(this->points_[0], this->points_[1], this->points_[2]);
	}

	Triangle Quad::triangle_1() const
	{
		return Triangle(this->points_[0], this->points_[2], this->points_[3]);
	}

	std::array<Triangle, 2> Quad::triangles() const
	{
		return
		{
			this->triangle_0(),
			this->triangle_1()
		};
	}

	bool Quad::operator==(const Quad& other) const
	{
		return this->points_[0] == other.points_[0] &&
			this->points_[1] == other.points_[1] &&
			this->points_[2] == other.points_[2] &&
			this->points_[3] == other.points_[3];
	}

	bool Quad::operator!=(const Quad& other) const
	{
		return !(*this == other);
	}

	Point2F Quad::center() const
	{
		const double sum_x =
			static_cast<double>(this->points_[0].x) +
			static_cast<double>(this->points_[1].x) +
			static_cast<double>(this->points_[2].x) +
			static_cast<double>(this->points_[3].x);
		const double sum_y =
			static_cast<double>(this->points_[0].y) +
			static_cast<double>(this->points_[1].y) +
			static_cast<double>(this->points_[2].y) +
			static_cast<double>(this->points_[3].y);
		return Point2F(
			static_cast<float>(sum_x * 0.25),
			static_cast<float>(sum_y * 0.25));
	}

}
