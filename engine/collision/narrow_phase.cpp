#include "engine/collision/narrow_phase.h"

#include "engine/math/circle.h"
#include "engine/math/quad.h"
#include "engine/math/rectangle_rotated.h"
#include "engine/math/rectanglef.h"
#include "engine/math/shape_type.h"
#include "engine/math/triangle.h"
#include "engine/math/vector2f.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace labrador
{
	namespace
	{
		// Every collidable shape other than a circle is a convex polygon of at
		// most four vertices. Shape has no virtual edge list, so the narrow phase
		// copies each shape's corners into this one fixed-size form and treats
		// every shape type the same way, with no allocation on the one path
		// PHILOSOPHY's performance section names outright.
		struct Axis2D
		{
			double x = 0.0;
			double y = 0.0;
		};

		Axis2D canonical_axis(const Axis2D& axis)
		{
			if (axis.x < 0.0 || (axis.x == 0.0 && axis.y < 0.0))
			{
				return Axis2D{ -axis.x, -axis.y };
			}
			return axis;
		}

		bool axis_less(const Axis2D& lhs, const Axis2D& rhs)
		{
			const Axis2D a = canonical_axis(lhs);
			const Axis2D b = canonical_axis(rhs);
			if (a.x != b.x)
			{
				return a.x < b.x;
			}
			return a.y < b.y;
		}

		struct Polygon
		{
			static constexpr int max_points = 4;

			Vector2F points[max_points];
			int count = 0;

			// Candidate unit edge normals retained in double so slanted edges
			// do not pick up float32 rounding overlaps during projection.
			Axis2D axes[max_points];
			int axis_count = 0;
		};

		// Fills `axes` from the first `edge_count` edges. Degenerate edges
		// contribute nothing. Every represented nonzero edge matters, however
		// short: removing one can remove the only separating axis of a thin
		// polygon. Double intermediates keep subtraction and normalization from
		// overflowing or underflowing for finite float coordinates.
		void fill_axes(Polygon& polygon, int edge_count)
		{
			for (int i = 0; i < edge_count; i++)
			{
				const Vector2F& start = polygon.points[i];
				const Vector2F& end = polygon.points[(i + 1) % polygon.count];
				const double x = static_cast<double>(end.x) - start.x;
				const double y = static_cast<double>(end.y) - start.y;
				const double length = std::hypot(x, y);
				if (!(length > 0.0) || !std::isfinite(length))
				{
					continue;
				}

				polygon.axes[polygon.axis_count] =
					Axis2D{ -y / length, x / length };
				polygon.axis_count++;
			}
		}

		// The downcasts are safe because shape_type() is the discriminator
		// every Shape implements, and they are static because this runs per
		// pair per frame.
		Polygon polygon_from(const Shape& shape)
		{
			Polygon polygon;

			switch (shape.shape_type())
			{
			case ShapeType::rectangle:
			{
				// Axis-aligned, so its own bounding box is the shape - no
				// cast needed and no precision lost. Reject non-positive or
				// non-finite extents so inverted boxes do not act as solid
				// colliders and narrow_phase stays consistent with test_AABB_AABB.
				const RectangleF box = shape.bounding_box();
				if (!std::isfinite(box.x) || !std::isfinite(box.y) ||
					!std::isfinite(box.width) || !std::isfinite(box.height) ||
					!(box.width > 0.0f) || !(box.height > 0.0f))
				{
					return polygon;
				}
				polygon.points[0] = box.top_left();
				polygon.points[1] = box.top_right();
				polygon.points[2] = box.bottom_right();
				polygon.points[3] = box.bottom_left();
				polygon.count = 4;

				// Known at compile time, and already unit. An axis-aligned
				// rectangle's edge normals are the cardinal directions
				// whatever its size or position, so this pair costs no
				// subtractions and, more to the point, no square roots.
				polygon.axes[0] = Axis2D{ 1.0, 0.0 };
				polygon.axes[1] = Axis2D{ 0.0, 1.0 };
				polygon.axis_count = 2;
				return polygon;
			}
			case ShapeType::triangle:
			{
				const Triangle& triangle = static_cast<const Triangle&>(shape);
				polygon.points[0] = triangle.point_0();
				polygon.points[1] = triangle.point_1();
				polygon.points[2] = triangle.point_2();
				polygon.count = 3;

				// No two edges of a triangle are parallel unless it is
				// degenerate, so all three normals are distinct.
				fill_axes(polygon, 3);
				return polygon;
			}
			case ShapeType::quad:
			{
				const Quad& quad = static_cast<const Quad&>(shape);
				polygon.points[0] = quad.point_0();
				polygon.points[1] = quad.point_1();
				polygon.points[2] = quad.point_2();
				polygon.points[3] = quad.point_3();
				polygon.count = 4;

				// A general convex quad has four distinct normals. It is
				// convex - Quad's constructor enforces that, and the
				// separating-axis theorem decides nothing otherwise.
				fill_axes(polygon, 4);
				return polygon;
			}
			case ShapeType::rectangle_rotated:
			{
				// Read straight off the shape, and NOT by building a
				// Quad from it: that would re-prove the convexity of corners
				// the rectangle already guarantees.
				const RectangleRotated& rotated =
					static_cast<const RectangleRotated&>(shape);
				polygon.points[0] = rotated.point_0();
				polygon.points[1] = rotated.point_1();
				polygon.points[2] = rotated.point_2();
				polygon.points[3] = rotated.point_3();
				polygon.count = 4;

				// The shape already validates these orthonormal axes. Reading
				// them avoids reconstructing a thin edge from rounded corners.
				polygon.axes[0] = Axis2D{
					static_cast<double>(rotated.x_axis().x),
					static_cast<double>(rotated.x_axis().y) };
				polygon.axes[1] = Axis2D{
					static_cast<double>(rotated.y_axis().x),
					static_cast<double>(rotated.y_axis().y) };
				polygon.axis_count = 2;
				return polygon;
			}
			case ShapeType::circle:
				// narrow_phase sends circles to their own measurements before
				// asking for a polygon, so only a new caller can reach this.
				throw std::invalid_argument(
					"narrow_phase: a circle is not a convex polygon");
			case ShapeType::none:
			default:
				throw std::invalid_argument(
					"narrow_phase: shape has no type");
			}
		}

		void project(const Polygon& polygon, const Axis2D& axis,
			double& min, double& max)
		{
			min = static_cast<double>(polygon.points[0].x) * axis.x +
				static_cast<double>(polygon.points[0].y) * axis.y;
			max = min;
			for (int i = 1; i < polygon.count; i++)
			{
				const double distance = static_cast<double>(polygon.points[i].x) * axis.x +
					static_cast<double>(polygon.points[i].y) * axis.y;
				min = std::min(min, distance);
				max = std::max(max, distance);
			}
		}

		// Whether the polygon encloses anything at all.
		//
		// Degenerate edges are already skipped when the axes are built, but
		// that is not enough on its own: three collinear points produce three
		// perfectly good non-zero edge normals, all parallel. Projected onto
		// any of them the shape is a single point, so both ways off the axis
		// are positive whenever the other shape straddles that line, and the
		// pair reports a confident overlap against a triangle with no
		// interior.
		//
		// Zero area is exactly the condition, and it is checked exactly:
		// a very thin triangle is a real shape and the separating-axis test
		// handles it correctly. Triangle permits a collinear one -
		// its constructor validates nothing - so this is caught here rather
		// than being assumed away.
		bool has_interior(const Polygon& polygon)
		{
			for (int i = 0; i < polygon.count; i++)
			{
				if (!std::isfinite(polygon.points[i].x)
					|| !std::isfinite(polygon.points[i].y))
				{
					return false;
				}
			}

			// A fan around the first vertex avoids subtracting large products
			// of world coordinates. Double also retains tiny nonzero areas.
			double area = 0.0;
			const Vector2F& origin = polygon.points[0];
			for (int i = 1; i + 1 < polygon.count; i++)
			{
				const Vector2F& a = polygon.points[i];
				const Vector2F& b = polygon.points[i + 1];
				area += (static_cast<double>(a.x) - origin.x)
					* (static_cast<double>(b.y) - origin.y)
					- (static_cast<double>(a.y) - origin.y)
					* (static_cast<double>(b.x) - origin.x);
			}
			return std::isfinite(area) && area != 0.0;
		}

		// What one candidate axis has to say about the pair.
		struct AxisTest
		{
			bool separated = true;
			// Signed so the caller does not have to guess which way to point
			// the normal: the axis, flipped if `a` is the one further along it.
			Axis2D normal;
			double penetration = 0.0;
		};

		// What one axis says about two intervals already projected onto it,
		// `a`'s and `b`'s. `axis` must be unit length, or the depths measured
		// on different axes are in different units and the smallest of them
		// means nothing.
		AxisTest test_intervals(double a_min, double a_max, double b_min,
			double b_max, const Axis2D& axis)
		{
			// The two ways off this axis, measured as the distance `a` would
			// travel: forwards until its trailing edge clears b, or backwards
			// until its leading edge does. Evaluated in double so a large
			// finite overlap does not get dropped because the opposite way out
			// overflowed float.
			const double forwards = b_max - a_min;
			const double backwards = a_max - b_min;

			// Stated as "both ways out are positive", so NaN reports separated.
			const bool overlapping = forwards > 0.0 && backwards > 0.0
				&& std::isfinite(forwards) && std::isfinite(backwards);
			if (!overlapping)
			{
				return AxisTest{};
			}

			AxisTest result;
			result.separated = false;
			bool use_positive = backwards < forwards;
			if (backwards == forwards)
			{
				// Order-inverting tie-break so swapping a and b flips the
				// normal for distinct concentric or symmetric intervals.
				const double a_center = a_min + a_max;
				const double b_center = b_min + b_max;
				if (a_center != b_center)
				{
					use_positive = a_center < b_center;
				}
				else
				{
					use_positive = (a_max - a_min) < (b_max - b_min);
				}
			}
			if (use_positive)
			{
				result.normal = axis;
				result.penetration = backwards;
			}
			else
			{
				result.normal = Axis2D{ -axis.x, -axis.y };
				result.penetration = forwards;
			}
			return result;
		}

		AxisTest test_axis(const Polygon& a, const Polygon& b, const Axis2D& axis)
		{
			double a_min = 0.0;
			double a_max = 0.0;
			double b_min = 0.0;
			double b_max = 0.0;
			project(a, axis, a_min, a_max);
			project(b, axis, b_min, b_max);
			return test_intervals(a_min, a_max, b_min, b_max, axis);
		}

		// Whether a polygon can take part in a contact at all: enough points,
		// at least one axis, and an interior.
		bool measurable(const Polygon& polygon)
		{
			return polygon.count >= 3 && polygon.axis_count > 0
				&& has_interior(polygon);
		}

		// The same question for a circle. A radius of zero encloses nothing,
		// and a negative one, which inflate() can produce, is not a shape.
		// Stricter than Circle::is_valid, which accepts a point.
		bool measurable(const Circle& circle)
		{
			return circle.is_valid() && circle.radius() > 0.0f;
		}

		// Two circles overlap along the line between their centres, by as
		// much as the radii exceed that distance. No other axis can be
		// shallower, so this is the whole measurement.
		//
		// Double intermediates keep the difference and its length from
		// overflowing for finite float coordinates, as in fill_axes.
		std::optional<Manifold> circle_circle(const Circle& a, const Circle& b)
		{
			if (!measurable(a) || !measurable(b))
			{
				return std::nullopt;
			}

			const double x = static_cast<double>(b.center().x) - a.center().x;
			const double y = static_cast<double>(b.center().y) - a.center().y;
			const double distance = std::hypot(x, y);
			const double depth =
				static_cast<double>(a.radius()) + b.radius() - distance;
			const float penetration = static_cast<float>(depth);
			if (!(penetration > 0.0f) || !std::isfinite(penetration))
			{
				return std::nullopt;
			}

			Manifold manifold;
			manifold.penetration = penetration;
			// Concentric circles have every direction as a least-penetration
			// axis. Positive x is a fixed choice, so the same pair always
			// separates the same way.
			manifold.normal = distance > 0.0
				? Vector2F(static_cast<float>(x / distance),
					static_cast<float>(y / distance))
				: Vector2F(1.0f, 0.0f);
			return manifold;
		}

		// A circle against a convex polygon, with the normal pointing from
		// the circle towards the polygon.
		//
		// The separating-axis theorem again, with one extra axis: the one
		// from the circle's centre towards the polygon's closest vertex. The
		// polygon's closest point to the centre lies either inside an edge,
		// whose normal is already a candidate, or at a vertex, which is then
		// the closest vertex, and the line from it to the centre is the
		// direction that separates or least penetrates the pair there. The
		// set therefore stays complete and the answer stays exact. A circle
		// projects onto a unit axis as its centre's projection plus and minus
		// its radius.
		std::optional<Manifold> circle_polygon(const Circle& circle,
			const Polygon& polygon)
		{
			if (!measurable(circle) || !measurable(polygon))
			{
				return std::nullopt;
			}

			const Vector2F center = circle.center();
			const float radius = circle.radius();

			Axis2D axes[Polygon::max_points + 1];
			int axis_count = 0;
			for (int i = 0; i < polygon.axis_count; i++)
			{
				axes[axis_count] = polygon.axes[i];
				axis_count++;
			}

			int closest = 0;
			double closest_distance = std::numeric_limits<double>::infinity();
			for (int i = 0; i < polygon.count; i++)
			{
				const double x = static_cast<double>(polygon.points[i].x) - center.x;
				const double y = static_cast<double>(polygon.points[i].y) - center.y;
				const double distance = std::hypot(x, y);
				if (distance < closest_distance)
				{
					closest = i;
					closest_distance = distance;
				}
			}

			// A centre exactly on a vertex has no direction to it, and needs
			// none: that vertex is on the boundary, so an edge normal already
			// measures the least penetration.
			if (closest_distance > 0.0 && std::isfinite(closest_distance))
			{
				const double x =
					static_cast<double>(polygon.points[closest].x) - center.x;
				const double y =
					static_cast<double>(polygon.points[closest].y) - center.y;
				axes[axis_count] = Axis2D{
					x / closest_distance,
					y / closest_distance };
				axis_count++;
			}

			Axis2D least_axis;
			bool have_axis = false;
			double least_penetration = std::numeric_limits<double>::infinity();
			for (int i = 0; i < axis_count; i++)
			{
				const double projected = static_cast<double>(center.x) * axes[i].x +
					static_cast<double>(center.y) * axes[i].y;
				const double wide_radius = static_cast<double>(radius);
				double polygon_min = 0.0;
				double polygon_max = 0.0;
				project(polygon, axes[i], polygon_min, polygon_max);
				const AxisTest test = test_intervals(projected - wide_radius,
					projected + wide_radius, polygon_min, polygon_max, axes[i]);
				if (test.separated)
				{
					return std::nullopt;
				}

				if (test.penetration < least_penetration ||
					(test.penetration == least_penetration &&
						(!have_axis || axis_less(test.normal, least_axis))))
				{
					least_axis = test.normal;
					least_penetration = test.penetration;
					have_axis = true;
				}
			}

			const Vector2F least_normal(
				static_cast<float>(least_axis.x),
				static_cast<float>(least_axis.y));
			const float penetration = static_cast<float>(least_penetration);
			if (!have_axis || least_normal == Vector2F::zero ||
				!(penetration > 0.0f) || !std::isfinite(penetration))
			{
				return std::nullopt;
			}

			return Manifold{ least_normal, penetration };
		}

		std::optional<Manifold> polygon_polygon(const Polygon& polygon_a,
			const Polygon& polygon_b)
		{
			if (!measurable(polygon_a) || !measurable(polygon_b))
			{
				// Nothing can overlap a shape that encloses no area, and a shape
				// with no axes has no edges worth testing.
				return std::nullopt;
			}

			Axis2D least_axis;
			bool have_axis = false;
			double least_penetration = std::numeric_limits<double>::infinity();

			const Polygon* const polygons[2] = { &polygon_a, &polygon_b };
			for (const Polygon* polygon : polygons)
			{
				for (int i = 0; i < polygon->axis_count; i++)
				{
					const AxisTest test =
						test_axis(polygon_a, polygon_b, polygon->axes[i]);
					if (test.separated)
					{
						return std::nullopt;
					}

					if (test.penetration < least_penetration ||
						(test.penetration == least_penetration &&
							(!have_axis || axis_less(test.normal, least_axis))))
					{
						least_axis = test.normal;
						least_penetration = test.penetration;
						have_axis = true;
					}
				}
			}

			const Vector2F least_normal(
				static_cast<float>(least_axis.x),
				static_cast<float>(least_axis.y));
			const float penetration = static_cast<float>(least_penetration);
			if (!have_axis || least_normal == Vector2F::zero ||
				!(penetration > 0.0f) || !std::isfinite(penetration))
			{
				return std::nullopt;
			}

			return Manifold{ least_normal, penetration };
		}
	}

	std::optional<Manifold> narrow_phase(const Shape& a, const Shape& b)
	{
		// The downcasts are safe for the reason polygon_from's are.
		const bool a_is_circle = a.shape_type() == ShapeType::circle;
		const bool b_is_circle = b.shape_type() == ShapeType::circle;
		if (a_is_circle && b_is_circle)
		{
			return circle_circle(static_cast<const Circle&>(a),
				static_cast<const Circle&>(b));
		}
		if (a_is_circle)
		{
			return circle_polygon(static_cast<const Circle&>(a), polygon_from(b));
		}
		if (b_is_circle)
		{
			// Measured from the circle's side, then turned round so the
			// normal still points from `a` towards `b`.
			std::optional<Manifold> manifold =
				circle_polygon(static_cast<const Circle&>(b), polygon_from(a));
			if (manifold.has_value())
			{
				manifold->normal = -manifold->normal;
			}
			return manifold;
		}
		return polygon_polygon(polygon_from(a), polygon_from(b));
	}
}
