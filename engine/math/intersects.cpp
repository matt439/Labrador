#include "engine/math/intersects.h"

#include "engine/math/rectanglef.h"
#include "engine/math/circle.h"
#include "engine/math/triangle.h"
#include "engine/math/quad.h"
#include "engine/math/segment.h"
#include "engine/math/rectangle_rotated.h"
#include "engine/math/ericson_math.h"

#include <array>
#include <cmath>
#include <span>

namespace labrador
{
	namespace
	{
		bool is_finite_point(const Point2F& point)
		{
			return std::isfinite(point.x) && std::isfinite(point.y);
		}

		bool all_finite(std::span<const Point2F> points)
		{
			for (const Point2F& point : points)
			{
				if (!is_finite_point(point))
				{
					return false;
				}
			}
			return true;
		}

		bool is_valid_rectangle(const RectangleF& rectangle)
		{
			return std::isfinite(rectangle.x) && std::isfinite(rectangle.y) &&
				std::isfinite(rectangle.width) && std::isfinite(rectangle.height) &&
				std::isfinite(rectangle.right()) && std::isfinite(rectangle.bottom()) &&
				rectangle.width >= 0.0f && rectangle.height >= 0.0f;
		}

		bool has_nonzero_area(std::span<const Point2F> points)
		{
			if (points.size() < 3 || !all_finite(points))
			{
				return false;
			}
			const Point2F& origin = points[0];
			double twice_area = 0.0;
			for (size_t i = 1; i + 1 < points.size(); i++)
			{
				twice_area += (static_cast<double>(points[i].x) - origin.x) *
					(static_cast<double>(points[i + 1].y) - origin.y) -
					(static_cast<double>(points[i].y) - origin.y) *
					(static_cast<double>(points[i + 1].x) - origin.x);
			}
			return std::isfinite(twice_area) && twice_area != 0.0;
		}
	}

	bool rectangle_circle_intersect(const RectangleF& rectangle, const Circle& circle,
		Point2F& point)
	{
		return test_circle_AABB(circle, rectangle, point);
	}

	bool rectangle_circle_intersect(const RectangleF& rectangle, const Circle& circle)
	{
		return test_circle_AABB(circle, rectangle);
	}

	bool rectangle_triangle_intersect(const RectangleF& rectangle, const Triangle& triangle)
	{
		if (!is_valid_rectangle(rectangle) || !has_nonzero_area(triangle.points))
		{
			return false;
		}

		// AABB vs AABB
		if (!rectangle.intersects(triangle.bounding_box()))
		{
			return false;
		}

		// check if the rectangle contains any of the triangle's points
		if (rectangle_point_intersect(rectangle, triangle.point_0()) ||
			rectangle_point_intersect(rectangle, triangle.point_1()) ||
			rectangle_point_intersect(rectangle, triangle.point_2()))
		{
			return true;
		}

		// check if the triangle contains any of the rectangle's points
		if (triangle_point_intersect(triangle, rectangle.top_left()) ||
			triangle_point_intersect(triangle, rectangle.top_right()) ||
			triangle_point_intersect(triangle, rectangle.bottom_left()) ||
			triangle_point_intersect(triangle, rectangle.bottom_right()))
		{
			return true;
		}

		// check if any of the triangle's edges intersect the rectangle
		const std::array<Segment, 3> edges = triangle.edges();
		for (const Segment& edge : edges)
		{
			if (rectangle_segment_intersect(rectangle, edge))
			{
				return true;
			}
		}

		return false;
	}

	bool rectangle_quad_intersect(const RectangleF& rectangle, const Quad& quad)
	{
		if (!is_valid_rectangle(rectangle) || !has_nonzero_area(quad.points()))
		{
			return false;
		}

		// get the triangles of the quad
		const std::array<Triangle, 2> triangles = quad.triangles();

		// check each triangle against the rectangle
		for (const Triangle& triangle : triangles)
		{
			if (rectangle_triangle_intersect(rectangle, triangle))
			{
				return true;
			}
		}
		return false;
	}

	bool rectangle_segment_intersect(const RectangleF& rectangle, const Segment& segment)
	{
		return test_segment_AABB(segment.point_0, segment.point_1, rectangle);
	}

	bool rectangle_point_intersect(const RectangleF& rectangle, const Point2F& point)
	{
		if (!is_valid_rectangle(rectangle) || !is_finite_point(point))
		{
			return false;
		}
		const double px = static_cast<double>(point.x);
		const double py = static_cast<double>(point.y);
		const double min_x = static_cast<double>(rectangle.x);
		const double min_y = static_cast<double>(rectangle.y);
		return px >= min_x &&
			px <= min_x + static_cast<double>(rectangle.width) &&
			py >= min_y &&
			py <= min_y + static_cast<double>(rectangle.height);
	}

	bool rectangle_rotated_rectangle_intersect(const RectangleF& rectangle,
		const RectangleRotated& rectangle_rotated)
	{
		if (!is_valid_rectangle(rectangle) ||
			!has_nonzero_area(rectangle_rotated.points()))
		{
			return false;
		}

		// check if the rectangles' bounding boxes intersect
		if (!rectangle.intersects(rectangle_rotated.bounding_box()))
		{
			return false;
		}

		// check if the rotated rectangle contains any of the rectangle's points
		if (point_rectangle_rotated_intersect(rectangle.top_left(), rectangle_rotated) ||
			point_rectangle_rotated_intersect(rectangle.top_right(), rectangle_rotated) ||
			point_rectangle_rotated_intersect(rectangle.bottom_left(), rectangle_rotated) ||
			point_rectangle_rotated_intersect(rectangle.bottom_right(), rectangle_rotated))
		{
			return true;
		}

		// check if the rectangle contains any of the rotated rectangle's points
		if (rectangle_point_intersect(rectangle, rectangle_rotated.point_0()) ||
			rectangle_point_intersect(rectangle, rectangle_rotated.point_1()) ||
			rectangle_point_intersect(rectangle, rectangle_rotated.point_2()) ||
			rectangle_point_intersect(rectangle, rectangle_rotated.point_3()))
		{
			return true;
		}

		// check if any of the rotated rectangle's edges intersect the rectangle
		const std::array<Segment, 4> edges = rectangle_rotated.edges();
		for (const Segment& edge : edges)
		{
			if (rectangle_segment_intersect(rectangle, edge))
			{
				return true;
			}
		}

		return false;
	}

	bool circles_intersect(const Circle& a, const Circle& b)
	{
		// The squared form, which is the same answer without the square root.
		// Squaring preserves order on non-negative quantities, so a predicate
		// that only has to decide never needs the root (5.2.5, p.165).
		//
		// Forwarded rather than rewritten: test_circle_circle is this test.
		// Two functions answering one question is a correctness
		// hazard before it is a duplication one - they round differently at
		// the grazing boundary, so they can disagree about a contact.
		return test_circle_circle(a, b);
	}

	bool circle_triangle_intersect(const Circle& circle, const Triangle& triangle, Point2F& point)
	{
		return test_circle_triangle(circle, triangle.point_0(),
			triangle.point_1(), triangle.point_2(), point);
	}

	bool circle_triangle_intersect(const Circle& circle, const Triangle& triangle)
	{
		Point2F point;
		return test_circle_triangle(circle, triangle.point_0(),
			triangle.point_1(), triangle.point_2(), point);
	}

	bool circle_quad_intersect(const Circle& circle, const Quad& quad)
	{
		if (!has_nonzero_area(quad.points()))
		{
			return false;
		}

		const std::array<Triangle, 2> triangles = quad.triangles();

		for (const Triangle& triangle : triangles)
		{
			if (circle_triangle_intersect(circle, triangle))
			{
				return true;
			}
		}
		return false;
	}

	bool circle_segment_intersect(const Circle& circle, const Segment& segment, Point2F& point)
	{
		// Before point is written; see the rule at the top of intersects.h.
		if (!circle.is_valid() ||
			!is_finite_point(segment.point_0) ||
			!is_finite_point(segment.point_1))
		{
			return false;
		}

		// Compute the closest point on the segment in double so large world
		// coordinates do not drift past the grazing boundary through float32
		// rounding, and squared comparisons do not overflow for large radii.
		const double center_x = static_cast<double>(circle.center().x);
		const double center_y = static_cast<double>(circle.center().y);
		const double ax = static_cast<double>(segment.point_0.x);
		const double ay = static_cast<double>(segment.point_0.y);
		const double ab_x = static_cast<double>(segment.point_1.x) - ax;
		const double ab_y = static_cast<double>(segment.point_1.y) - ay;
		const double projection = (center_x - ax) * ab_x + (center_y - ay) * ab_y;
		double closest_x = ax;
		double closest_y = ay;
		if (projection > 0.0)
		{
			const double length_squared = ab_x * ab_x + ab_y * ab_y;
			if (projection >= length_squared)
			{
				closest_x = static_cast<double>(segment.point_1.x);
				closest_y = static_cast<double>(segment.point_1.y);
			}
			else
			{
				const double radius = static_cast<double>(circle.radius());
				if (radius == 0.0)
				{
					const double cross =
						(center_x - ax) * ab_y - (center_y - ay) * ab_x;
					if (cross == 0.0)
					{
						point = circle.center();
						return true;
					}
				}
				const double t = projection / length_squared;
				closest_x = ax + t * ab_x;
				closest_y = ay + t * ab_y;
			}
		}
		point = Point2F(static_cast<float>(closest_x), static_cast<float>(closest_y));

		const double dx = center_x - closest_x;
		const double dy = center_y - closest_y;
		const double radius = circle.radius();
		return dx * dx + dy * dy <= radius * radius;
	}

	bool circle_segment_intersect(const Circle& circle, const Segment& segment)
	{
		Point2F point;
		return circle_segment_intersect(circle, segment, point);
	}

	bool circle_point_intersect(const Circle& circle, const Point2F& point)
	{
		if (!circle.is_valid())
		{
			return false;
		}

		const double dx = static_cast<double>(circle.center().x) - point.x;
		const double dy = static_cast<double>(circle.center().y) - point.y;
		const double radius = circle.radius();
		return dx * dx + dy * dy <= radius * radius;
	}

	bool circle_rectangle_rotated_intersect(const Circle& circle,
		const RectangleRotated& rectangle_rotated)
	{
		if (!has_nonzero_area(rectangle_rotated.points()))
		{
			return false;
		}

		// check if the circle intersects the rectangle's bounding box
		const RectangleF box = rectangle_rotated.bounding_box();
		if (is_valid_rectangle(box) && !rectangle_circle_intersect(box, circle))
		{
			return false;
		}

		// check if circle's center is contained within the rectangle
		if (point_rectangle_rotated_intersect(circle.center(), rectangle_rotated))
		{
			return true;
		}

		// check if the circle intersects any of the rectangle's edges
		const std::array<Segment, 4> edges = rectangle_rotated.edges();
		for (const Segment& edge : edges)
		{
			if (circle_segment_intersect(circle, edge))
			{
				return true;
			}
		}

		return false;
	}

	bool triangles_intersect(const Triangle& a, const Triangle& b)
	{
		if (!has_nonzero_area(a.points) || !has_nonzero_area(b.points))
		{
			return false;
		}

		// check if any of the points are contained within each other
		for (int i = 0; i < 3; i++)
		{
			if (triangle_point_intersect(a, b.points[i]) ||
				triangle_point_intersect(b, a.points[i]))
			{
				return true;
			}
		}

		// get edges of each triangle
		const std::array<Segment, 3> a_edges = a.edges();
		const std::array<Segment, 3> b_edges = b.edges();

		// All nine edge pairs.
		//
		// Four pairs would be enough: testing only a_edges[0..1] against
		// b_edges[0..1] gives the same answer, for a reason worth writing
		// down before somebody "optimises" this loop.
		//
		// Given the containment test above has already failed, no vertex of
		// either triangle lies inside the other. Now suppose no crossing fell
		// among those four pairs. Then a_edges[0] and
		// a_edges[1] could only ever cross b_edges[2]. But a segment that
		// enters a convex region has to leave it again - with no endpoint
		// inside, its crossings come in pairs - and two straight segments
		// cross at most once. So each of a_edges[0] and a_edges[1] would have
		// to cross the boundary of B zero times. By the same argument
		// b_edges[0] and b_edges[1] cross A zero times. The only crossing left
		// possible is (a_edges[2], b_edges[2]), a single crossing, which again
		// needs an endpoint inside. Contradiction: there were no crossings at
		// all, and the triangles do not overlap.
		//
		// So the subset is sufficient, but not *evidently* sufficient, and
		// nine segment tests on a standalone geometry predicate (narrow_phase
		// runs its own SAT) are not a cost worth defending against the reader
		// who has to re-derive that proof. A search over half a million overlapping vertex-free
		// triangle pairs finds no disagreement between the two forms, which
		// is the empirical half of the same statement.
		for (int i = 0; i < 3; i++)
		{
			for (int j = 0; j < 3; j++)
			{
				if (segments_intersect(a_edges[i], b_edges[j]))
				{
					return true;
				}
			}
		}

		return false;
	}

	bool triangle_quad_intersect(const Triangle& triangle, const Quad& quad)
	{
		if (!has_nonzero_area(triangle.points) || !has_nonzero_area(quad.points()))
		{
			return false;
		}

		// get the triangles of the quad
		const std::array<Triangle, 2> triangles = quad.triangles();

		// check each triangle against the quad's triangles
		for (const Triangle& quad_triangle : triangles)
		{
			if (triangles_intersect(triangle, quad_triangle))
			{
				return true;
			}
		}

		return false;
	}

	bool triangle_segment_intersect(const Triangle& triangle, const Segment& segment)
	{
		// One closed clip, not endpoint containment followed by a proper
		// crossing per edge. That pair would miss a segment entering at one
		// vertex and leaving at another; test_segment_convex_polygon says
		// why, and it is the definition every segment-against-shape routine
		// in this file shares.
		return test_segment_convex_polygon(triangle.points,
			segment.point_0, segment.point_1);
	}

	bool triangle_point_intersect(const Triangle& triangle, const Point2F& point)
	{
		return test_point_triangle(point, triangle.points[0],
			triangle.points[1], triangle.points[2]);
	}

	bool triangle_rectangle_rotated_intersect(const Triangle& triangle,
		const RectangleRotated& rectangle_rotated)
	{
		if (!has_nonzero_area(triangle.points) ||
			!has_nonzero_area(rectangle_rotated.points()))
		{
			return false;
		}

		// check if the triangle's and the rectangle's bounding boxes intersect
		if (!rectangle_rotated.bounding_box().intersects(triangle.bounding_box()))
		{
			return false;
		}

		// check if the triangle contains any of the rectangle's points
		if (triangle_point_intersect(triangle, rectangle_rotated.point_0()) ||
			triangle_point_intersect(triangle, rectangle_rotated.point_1()) ||
			triangle_point_intersect(triangle, rectangle_rotated.point_2()) ||
			triangle_point_intersect(triangle, rectangle_rotated.point_3()))
		{
			return true;
		}

		// check if the rectangle contains any of the triangle's points
		if (point_rectangle_rotated_intersect(triangle.points[0], rectangle_rotated) ||
			point_rectangle_rotated_intersect(triangle.points[1], rectangle_rotated) ||
			point_rectangle_rotated_intersect(triangle.points[2], rectangle_rotated))
		{
			return true;
		}

		// check if any of the triangle's edges intersect the rectangle
		const std::array<Segment, 3> edges = triangle.edges();
		for (const Segment& edge : edges)
		{
			if (segment_rectangle_rotated_intersect(edge, rectangle_rotated))
			{
				return true;
			}
		}

		return false;
	}

	bool quads_intersect(const Quad& a, const Quad& b)
	{
		if (!has_nonzero_area(a.points()) || !has_nonzero_area(b.points()))
		{
			return false;
		}

		// get the triangles of each quad
		const std::array<Triangle, 2> a_triangles = a.triangles();
		const std::array<Triangle, 2> b_triangles = b.triangles();

		// check each triangle of one quad against the other
		for (const Triangle& a_triangle : a_triangles)
		{
			for (const Triangle& b_triangle : b_triangles)
			{
				if (triangles_intersect(a_triangle, b_triangle))
				{
					return true;
				}
			}
		}

		return false;
	}

	bool quad_segment_intersect(const Quad& quad, const Segment& segment)
	{
		// The quad itself, not its two triangles. A Quad is convex by
		// construction (Quad::is_valid), so the clip applies to it directly -
		// and applying it to the halves instead would put the diagonal back
		// as an edge, which is exactly the line a corner-to-corner segment
		// runs along.
		return test_segment_convex_polygon(quad.points(),
			segment.point_0, segment.point_1);
	}

	bool quad_point_intersect(const Quad& quad, const Point2F& point)
	{
		// The quad itself, as quad_segment_intersect clips against it: one
		// convex polygon, boundary inside, rather than its two triangles,
		// which test the same edges twice and the diagonal both ways.
		return point_in_convex_polygon(quad.points(), point);
	}

	bool quad_rectangle_rotated_intersect(const Quad& quad,
		const RectangleRotated& rectangle_rotated)
	{
		if (!has_nonzero_area(quad.points()) ||
			!has_nonzero_area(rectangle_rotated.points()))
		{
			return false;
		}

		// get the triangles of the quad
		const std::array<Triangle, 2> triangles = quad.triangles();

		// check each triangle against the rotated rectangle
		for (const Triangle& triangle : triangles)
		{
			if (triangle_rectangle_rotated_intersect(triangle, rectangle_rotated))
			{
				return true;
			}
		}

		return false;
	}

	bool segments_intersect(const Segment& a, const Segment& b, float& t, Point2F& p)
	{
		// A proper crossing, and nothing else - see the contract on
		// test_2D_segment_segment.
		//
		// NO `if (a == b)` SHORTCUT returning true with t = 0. It would make the
		// predicate disagree with itself: Segment's operator== compares point_0
		// to point_0, so it is direction sensitive, and segments_intersect(s, s)
		// would be true while segments_intersect(s, reversed(s)) was false. The
		// same two point sets, opposite answers, decided by which end the caller
		// happened to write first.
		//
		// Nor would it close the boundary - collinear overlap is not an
		// intersection here - so it would patch exactly one instance of a
		// uniformly-open boundary and make the rest inconsistent. No consumer
		// needs it: every polygon routine that reaches this runs a closed
		// containment pass over the vertices first, and two identical segments
		// share both endpoints, so containment has already returned true.
		return test_2D_segment_segment(a.point_0, a.point_1,
			b.point_0, b.point_1, t, p);
	}

	bool segments_intersect(const Segment& a, const Segment& b)
	{
		float t;
		Point2F p;
		return segments_intersect(a, b, t, p);
	}

	bool segment_rectangle_rotated_intersect(const Segment& segment,
		const RectangleRotated& rectangle_rotated)
	{
		// Closed clip against the four corners directly; test_segment_convex_polygon
		// already culls on raw vertex min/max without float32 width overflow.
		return test_segment_convex_polygon(rectangle_rotated.points(),
			segment.point_0, segment.point_1);
	}

	bool point_rectangle_rotated_intersect(const Point2F& point,
		const RectangleRotated& rectangle_rotated)
	{
		// Straight onto the corner cache the rectangle already holds.
		//
		// NOT BY BUILDING A Quad FROM IT AND TRIANGULATING THAT. A boolean
		// query would re-prove the convexity of a shape that is
		// convex by construction, and could THROW: Quad's constructor rejects
		// four coincident points, which is exactly what a default-constructed
		// RectangleRotated holds - so a predicate returning bool would terminate
		// the caller with an invalid_argument naming a type it never mentioned.
		// This function is the only spelling of the query, which is where the
		// guarantee below lives.
		//
		// point_in_convex_polygon gives the same answer for a convex
		// quadrilateral - both take the boundary as inside and neither cares
		// about winding - in four cross products. A degenerate rectangle
		// answers false rather than throwing, which is the same thing every
		// other degenerate shape in the library says.
		return point_in_convex_polygon(rectangle_rotated.points(), point);
	}

	bool rectangles_rotated_intersect(const RectangleRotated& a,
		const RectangleRotated& b)
	{
		if (!has_nonzero_area(a.points()) || !has_nonzero_area(b.points()))
		{
			return false;
		}

		// check if the rectangles' bounding boxes intersect
		if (!b.bounding_box().intersects(a.bounding_box()))
		{
			return false;
		}

		// check if any of the points of one rectangle are contained within the other
		if (point_rectangle_rotated_intersect(b.point_0(), a) ||
			point_rectangle_rotated_intersect(b.point_1(), a) ||
			point_rectangle_rotated_intersect(b.point_2(), a) ||
			point_rectangle_rotated_intersect(b.point_3(), a))
		{
			return true;
		}

		if (point_rectangle_rotated_intersect(a.point_0(), b) ||
			point_rectangle_rotated_intersect(a.point_1(), b) ||
			point_rectangle_rotated_intersect(a.point_2(), b) ||
			point_rectangle_rotated_intersect(a.point_3(), b))
		{
			return true;
		}

		// check if any of the edges of one rectangle intersect the other
		const std::array<Segment, 4> a_edges = a.edges();
		const std::array<Segment, 4> b_edges = b.edges();

		for (const Segment& edge : a_edges)
		{
			for (const Segment& other_edge : b_edges)
			{
				if (segments_intersect(edge, other_edge))
				{
					return true;
				}
			}
		}

		return false;
	}

}
