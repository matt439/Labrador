#include <doctest/doctest.h>

#include "engine/math/circle.h"
#include "engine/math/rectangle_rotated.h"
#include "engine/math/rectanglef.h"
#include "engine/math/scalar.h"
#include "engine/math/segment.h"
#include "engine/math/triangle.h"
#include "engine/math/vector2f.h"
#include "engine/math/ericson_math.h"

#include <array>
#include <cfloat>
#include <cmath>
#include <limits>
#include <span>

using namespace labrador;

TEST_SUITE("EricsonMath")
{
	TEST_CASE("the closest point on an AABB is the point inside, or the clamp outside")
	{
		RectangleF a(0.0f, 0.0f, 10.0f, 10.0f);
		Point2F p, closest;

		// p is inside a
		p = Point2F(5.0f, 5.0f);
		closest_pt_point_AABB(p, a, closest);
		CHECK(closest == p);

		// p is outside a
		p = Point2F(15.0f, 15.0f);
		closest_pt_point_AABB(p, a, closest);
		CHECK(closest == Point2F(10.0f, 10.0f));

		// p is outside a
		p = Point2F(-5.0f, -5.0f);
		closest_pt_point_AABB(p, a, closest);
		CHECK(closest == Point2F(0.0f, 0.0f));

		// p is outside a
		p = Point2F(5.0f, 15.0f);
		closest_pt_point_AABB(p, a, closest);
		CHECK(closest == Point2F(5.0f, 10.0f));

		// p is just inside a
		const float inside = std::nextafter(10.0f, 0.0f);
		p = Point2F(inside, inside);
		closest_pt_point_AABB(p, a, closest);
		CHECK(closest == p);

		// p is just outside a
		const float outside = std::nextafter(10.0f, 20.0f);
		p = Point2F(outside, outside);
		closest_pt_point_AABB(p, a, closest);
		CHECK(closest == Point2F(10.0f, 10.0f));
	}
	TEST_CASE("signed_area measures a polygon, and its sign is the winding")
	{
		const std::array<Point2F, 4> square = {
			Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f),
			Point2F(10.0f, 10.0f), Point2F(0.0f, 10.0f) };
		const std::array<Point2F, 4> reversed = {
			Point2F(0.0f, 10.0f), Point2F(10.0f, 10.0f),
			Point2F(10.0f, 0.0f), Point2F(0.0f, 0.0f) };

		CHECK(signed_area(square) == 100.0f);
		CHECK(signed_area(reversed) == -100.0f);

		// The polygon closes itself; the caller does not repeat the first
		// vertex at the end.
		const std::array<Point2F, 3> triangle = {
			Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f), Point2F(0.0f, 10.0f) };
		CHECK(signed_area(triangle) == 50.0f);

		// Which is half of what the triangle predicate reports, since that
		// one returns twice the area.
		CHECK(signed_area(triangle) ==
			signed_2D_tri_area(triangle[0], triangle[1], triangle[2]) / 2.0f);
	}
	TEST_CASE("signed_area is zero for everything that encloses nothing")
	{
		const std::array<Point2F, 2> segment = {
			Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f) };
		CHECK(signed_area(segment) == 0.0f);
		CHECK(signed_area(std::span<const Point2F>{}) == 0.0f);

		// Collinear, and a repeated vertex.
		const std::array<Point2F, 3> flat = {
			Point2F(0.0f, 0.0f), Point2F(5.0f, 0.0f), Point2F(10.0f, 0.0f) };
		const std::array<Point2F, 3> doubled = {
			Point2F(3.0f, 3.0f), Point2F(3.0f, 3.0f), Point2F(9.0f, 9.0f) };
		CHECK(signed_area(flat) == 0.0f);
		CHECK(signed_area(doubled) == 0.0f);
	}
	TEST_CASE("signed_area stays exact at world coordinates in the thousands")
	{
		// Thousands of units from the origin, the raw coordinates form
		// products near 3e7, and consecutive floats up there are 2 apart.
		// Summing four of those and cancelling down to the area of a small
		// shape leaves an error set by the size of the world rather than
		// the size of the shape - this square comes out as 176.0 computed
		// that way, against a true 176.88. Taken relative to the first
		// vertex, every product is the size of the polygon and the answer
		// is exactly the width times the height.
		//
		// Round coordinates hide this: a 40-unit tile at (6200, 5000) has
		// products that are all exactly representable, so both
		// formulations agree and prove nothing.
		constexpr float left = 6232.75f;
		constexpr float top = 5408.46f;
		constexpr float side = 13.3f;

		const std::array<Point2F, 4> tile = {
			Point2F(left, top), Point2F(left + side, top),
			Point2F(left + side, top + side), Point2F(left, top + side) };

		// The side lengths the corners actually store, once each sum has
		// been rounded to a float.
		const float width = tile[1].x - tile[0].x;
		const float height = tile[2].y - tile[1].y;

		CHECK(signed_area(tile) == width * height);
		CHECK(signed_area(tile) != 176.0f);
	}
	TEST_CASE("signed_area of a quad agrees with the cross of its diagonals")
	{
		// Ericson notes the quad case collapses to one cross product of
		// the diagonals rather than a term per edge. The identity is real
		// but the direction matters: it is cross(A - C, B - D), and
		// cross(C - A, B - D) gives twice the area negated.
		const std::array<Point2F, 4> quad = {
			Point2F(1.0f, 2.0f), Point2F(9.0f, 1.0f),
			Point2F(11.0f, 7.0f), Point2F(2.0f, 8.0f) };

		const float twice = 2.0f * signed_area(quad);

		CHECK(twice == Vector2F::cross(quad[0] - quad[2], quad[1] - quad[3]));
		CHECK(-twice == Vector2F::cross(quad[2] - quad[0], quad[1] - quad[3]));
	}
	TEST_CASE("point_in_convex_polygon takes the boundary as inside")
	{
		const std::array<Point2F, 4> square = {
			Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f),
			Point2F(10.0f, 10.0f), Point2F(0.0f, 10.0f) };

		CHECK(point_in_convex_polygon(square, Point2F(5.0f, 5.0f)));
		CHECK(point_in_convex_polygon(square, Point2F(5.0f, 0.0f)));
		CHECK(point_in_convex_polygon(square, Point2F(0.0f, 0.0f)));

		CHECK_FALSE(point_in_convex_polygon(square, Point2F(15.0f, 5.0f)));
		CHECK_FALSE(point_in_convex_polygon(square, Point2F(-1.0f, 5.0f)));

		// Diagonally past a corner: outside, though it is beyond only one
		// of the two edges that meet there by a whole unit.
		CHECK_FALSE(point_in_convex_polygon(square, Point2F(11.0f, 11.0f)));
	}
	TEST_CASE("point_in_convex_polygon does not care which way the caller wound it")
	{
		const std::array<Point2F, 3> forwards = {
			Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f), Point2F(0.0f, 10.0f) };
		const std::array<Point2F, 3> backwards = {
			Point2F(0.0f, 10.0f), Point2F(10.0f, 0.0f), Point2F(0.0f, 0.0f) };

		const Point2F inside(2.0f, 2.0f);
		const Point2F outside(9.0f, 9.0f);

		CHECK(point_in_convex_polygon(forwards, inside));
		CHECK(point_in_convex_polygon(backwards, inside));
		CHECK_FALSE(point_in_convex_polygon(forwards, outside));
		CHECK_FALSE(point_in_convex_polygon(backwards, outside));
	}
	TEST_CASE("point_in_convex_polygon rejects what encloses nothing")
	{
		const std::array<Point2F, 2> segment = {
			Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f) };

		CHECK_FALSE(point_in_convex_polygon(segment, Point2F(5.0f, 0.0f)));
		CHECK_FALSE(point_in_convex_polygon(std::span<const Point2F>{},
			Point2F(0.0f, 0.0f)));
	}
	TEST_CASE("a zero-length segment is its own closest point, not a NaN")
	{
		// Reachable: circle_segment_intersect forwards straight into this,
		// with edges pulled from a shape. Dividing by the segment's zero
		// length would give NaN, which fails every comparison, so both clamps
		// would decline to catch it and the caller would compare
		// NaN <= radius - false - and report no intersection.
		const Point2F point(3.0f, 4.0f);
		const Point2F degenerate(10.0f, 10.0f);

		float t = -1.0f;
		Point2F closest;
		closest_pt_point_segment(point, degenerate, degenerate, t, closest);

		CHECK(t == 0.0f);
		CHECK(closest == degenerate);
		CHECK_FALSE(std::isnan(closest.x));
		CHECK_FALSE(std::isnan(closest.y));
	}
	TEST_CASE("a collinear triangle contains nothing, and says so")
	{
		// Two natural spellings get this wrong. A barycentric form divides
		// by the triangle's determinant, zero here, and answers "outside"
		// for the whole plane only because every comparison against NaN is
		// false. A sign form accepts every point whose signed area against
		// all three edges is zero, which is the entire infinite supporting
		// line.
		//
		// A shape with no area encloses nothing, which is what
		// signed_area says about these same three points. So: nothing is
		// inside, on the line or off it, near the vertices or a thousand
		// units past them.
		const Point2F a(0.0f, 0.0f);
		const Point2F b(5.0f, 0.0f);
		const Point2F c(10.0f, 0.0f);

		CHECK_FALSE(test_point_triangle(Point2F(2.0f, 0.0f), a, b, c));
		CHECK_FALSE(test_point_triangle(Point2F(2.0f, 3.0f), a, b, c));

		// On the supporting line but far outside the vertices, which the
		// sign form would call inside.
		CHECK_FALSE(test_point_triangle(Point2F(-1000.0f, 0.0f), a, b, c));

		// A vertex of a shape that has none.
		CHECK_FALSE(test_point_triangle(a, a, b, c));
	}
	TEST_CASE("a triangle with two coincident vertices has a closest point, not a NaN")
	{
		// The sibling of "a zero-length segment is its own closest point,
		// not a NaN", and the same arithmetic: the AB edge region divides
		// by dot(ab, ab), which is zero when a and b are the same point.
		// test_circle_triangle returns the result as the contact point on
		// the branch that reports a hit, so a NaN here would tell a caller
		// that two things touch at (NaN, NaN).
		const Point2F a(0.0f, 0.0f);
		const Point2F b(0.0f, 0.0f);
		const Point2F c(10.0f, 0.0f);

		// Not merely finite: correct. With a and b coincident the shape is
		// the segment a-c, so the closest point to (5, 1) is (5, 0).
		// Returning a instead would also be NaN-free and would be wrong by
		// five units.
		const Point2F closest = closest_pt_point_triangle(
			Point2F(5.0f, 1.0f), a, b, c);

		CHECK_FALSE(std::isnan(closest.x));
		CHECK_FALSE(std::isnan(closest.y));
		CHECK(closest == Point2F(5.0f, 0.0f));

		// Beyond each end, where the vertex regions answer.
		CHECK(closest_pt_point_triangle(Point2F(-4.0f, 3.0f), a, b, c) == a);
		CHECK(closest_pt_point_triangle(Point2F(14.0f, 3.0f), a, b, c) == c);

		// All three vertices the same, approached from anywhere.
		const Point2F degenerate = closest_pt_point_triangle(
			Point2F(3.0f, 4.0f), a, b, a);

		CHECK_FALSE(std::isnan(degenerate.x));
		CHECK_FALSE(std::isnan(degenerate.y));
		CHECK(degenerate == a);

		// And the circle test that consumes it reports a usable point.
		Point2F contact;
		const Circle circle(Point2F(5.0f, 1.0f), 5.0f);

		CHECK(test_circle_triangle(circle, a, b, c, contact));
		CHECK_FALSE(std::isnan(contact.x));
		CHECK_FALSE(std::isnan(contact.y));
	}
	TEST_CASE("a NaN coordinate is inside nothing and hits nothing")
	{
		// The companion to "a NaN coordinate makes test_AABB_AABB report
		// no intersection". All three predicates answer a poisoned input the
		// same way, which is what these pin: the natural spelling of two of
		// them answers "yes".
		const float nan = std::numeric_limits<float>::quiet_NaN();

		const Point2F polygon[4] = { Point2F(0.0f, 0.0f),
			Point2F(10.0f, 0.0f), Point2F(10.0f, 10.0f),
			Point2F(0.0f, 10.0f) };

		CHECK_FALSE(point_in_convex_polygon(polygon, Point2F(nan, 5.0f)));
		CHECK_FALSE(point_in_convex_polygon(polygon, Point2F(5.0f, nan)));

		// A poisoned vertex, rather than a poisoned query point.
		const Point2F poisoned[4] = { Point2F(nan, 0.0f),
			Point2F(10.0f, 0.0f), Point2F(10.0f, 10.0f),
			Point2F(0.0f, 10.0f) };

		CHECK_FALSE(point_in_convex_polygon(poisoned, Point2F(5.0f, 5.0f)));

		const RectangleF box(0.0f, 0.0f, 10.0f, 10.0f);

		CHECK_FALSE(test_segment_AABB(Point2F(nan, 5.0f),
			Point2F(20.0f, 5.0f), box));
		CHECK_FALSE(test_segment_AABB(Point2F(-20.0f, 5.0f),
			Point2F(20.0f, nan), box));
		CHECK_FALSE(test_segment_AABB(Point2F(-20.0f, 5.0f),
			Point2F(20.0f, 5.0f), RectangleF(nan, 0.0f, 10.0f, 10.0f)));

		// The segment that does cross it is unaffected.
		CHECK(test_segment_AABB(Point2F(-20.0f, 5.0f),
			Point2F(20.0f, 5.0f), box));

		// Diagonal corner misses whose AABBs overlap both axes (cross-product separating axis).
		CHECK_FALSE(test_segment_AABB(Point2F(-5.0f, 6.0f),
			Point2F(4.0f, 15.0f), box));
		CHECK_FALSE(test_segment_AABB(Point2F(6.0f, -5.0f),
			Point2F(15.0f, 4.0f), box));
		CHECK_FALSE(test_segment_AABB(Point2F(-2.0f, 10.1f),
			Point2F(12.0f, 10.1f), box));
	}
	TEST_CASE("a point in a triangle does not depend on the winding")
	{
		const Point2F a(0.0f, 0.0f);
		const Point2F b(10.0f, 0.0f);
		const Point2F c(0.0f, 10.0f);
		const Point2F inside(2.0f, 2.0f);
		const Point2F outside(9.0f, 9.0f);

		CHECK(test_point_triangle(inside, a, b, c));
		CHECK(test_point_triangle(inside, a, c, b));
		CHECK_FALSE(test_point_triangle(outside, a, b, c));
		CHECK_FALSE(test_point_triangle(outside, a, c, b));

		// The boundary is inside, as the barycentric form's
		// v >= 0 && w >= 0 && v + w <= 1 states it.
		CHECK(test_point_triangle(Point2F(5.0f, 0.0f), a, b, c));
		CHECK(test_point_triangle(a, a, b, c));
	}
	TEST_CASE("a NaN coordinate makes test_AABB_AABB report no intersection")
	{
		// The rejecting form - "return false if separated on either axis,
		// otherwise true" - reports the opposite: it reaches its accept branch
		// by falling through, and NaN fails every comparison, so a single bad
		// coordinate gives a box that intersects everything in the world, and
		// an out-of-bounds check built on it never fires.
		const float nan = std::numeric_limits<float>::quiet_NaN();
		const RectangleF good(0.0f, 0.0f, 10.0f, 10.0f);
		const RectangleF poisoned(nan, 0.0f, 10.0f, 10.0f);

		CHECK_FALSE(test_AABB_AABB(poisoned, good));
		CHECK_FALSE(test_AABB_AABB(good, poisoned));

		// Ordinary answers are unchanged, including the closed boundary
		// that contacts.cpp depends on: boxes sharing only an edge still
		// intersect.
		CHECK(test_AABB_AABB(good, RectangleF(5.0f, 5.0f, 10.0f, 10.0f)));
		CHECK(test_AABB_AABB(good, RectangleF(10.0f, 0.0f, 10.0f, 10.0f)));
		CHECK_FALSE(test_AABB_AABB(good, RectangleF(11.0f, 0.0f, 10.0f, 10.0f)));
	}
	TEST_CASE("signed_2D_tri_area is twice the area, signed by the winding")
	{
		Point2F a(0.0f, 0.0f);
		Point2F b(10.0f, 0.0f);
		Point2F c(0.0f, 10.0f);

		// a, b, c are in counter-clockwise order
		CHECK(signed_2D_tri_area(a, b, c) == 100.0f);

		// a, b, c are in clockwise order
		CHECK(signed_2D_tri_area(a, c, b) == -100.0f);

		// a, b, c are collinear
		CHECK(signed_2D_tri_area(a, b, Point2F(20.0f, 0.0f)) == 0.0f);
	}
	TEST_CASE("test_2D_segment_segment reports the crossing point and its parameter")
	{
		float t;
		Point2F p;
		Segment s1(Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f));

		// s1 and s2 intersect
		Segment s2(Point2F(5.0f, -5.0f), Point2F(5.0f, 5.0f));
		CHECK(test_2D_segment_segment(s1.point_0, s1.point_1,
			s2.point_0, s2.point_1, t, p));
		CHECK(p == Point2F(5.0f, 0.0f));
		CHECK(t == 0.5f);

		// s1 and s2 not intersecting
		s2 = Segment(Point2F(15.0f, -5.0f), Point2F(15.0f, 5.0f));
		CHECK_FALSE(test_2D_segment_segment(s1.point_0, s1.point_1,
			s2.point_0, s2.point_1, t, p));

		// T-junction, shared endpoint, collinear overlap/disjoint, zero-length, NaN/Inf, out-param preservation.
		t = -1.0f;
		p = Point2F(99.0f, 99.0f);
		CHECK_FALSE(test_2D_segment_segment(Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f),
			Point2F(20.0f, 0.0f), Point2F(30.0f, 0.0f), t, p));
		CHECK(t == -1.0f);
		CHECK(p == Point2F(99.0f, 99.0f));

		CHECK_FALSE(test_2D_segment_segment(Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f),
			Point2F(10.0f, 0.0f), Point2F(10.0f, 10.0f), t, p));

		CHECK_FALSE(test_2D_segment_segment(Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f),
			Point2F(5.0f, 0.0f), Point2F(5.0f, 8.0f), t, p));

		const float nan = std::numeric_limits<float>::quiet_NaN();
		const float inf = std::numeric_limits<float>::infinity();
		CHECK_FALSE(test_2D_segment_segment(Point2F(nan, 0.0f), Point2F(10.0f, 0.0f),
			Point2F(5.0f, -5.0f), Point2F(5.0f, 5.0f), t, p));
		CHECK_FALSE(test_2D_segment_segment(Point2F(0.0f, 0.0f), Point2F(inf, 0.0f),
			Point2F(5.0f, -5.0f), Point2F(5.0f, 5.0f), t, p));
		CHECK_FALSE(test_2D_segment_segment(Point2F(5.0f, 5.0f), Point2F(5.0f, 5.0f),
			Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f), t, p));

		// strictly_opposite_sides and closest_pt_point_triangle vertex B/C, edge AC, NaN p.
		CHECK(strictly_opposite_sides(-1.0f, 1.0f));
		CHECK(strictly_opposite_sides(1.0f, -1.0f));
		CHECK_FALSE(strictly_opposite_sides(0.0f, 1.0f));
		CHECK_FALSE(strictly_opposite_sides(1.0f, 2.0f));
		CHECK_FALSE(strictly_opposite_sides(nan, 1.0f));

		const Point2F ta(0.0f, 0.0f), tb(10.0f, 0.0f), tc(0.0f, 10.0f);
		CHECK(closest_pt_point_triangle(Point2F(15.0f, -2.0f), ta, tb, tc) == tb);
		CHECK(closest_pt_point_triangle(Point2F(-2.0f, 15.0f), ta, tb, tc) == tc);
		CHECK(closest_pt_point_triangle(Point2F(-5.0f, 5.0f), ta, tb, tc) == Point2F(0.0f, 5.0f));
		const Point2F nan_pt = closest_pt_point_triangle(Point2F(nan, 1.0f), ta, tb, tc);
		CHECK(std::isnan(nan_pt.x));
	}
	TEST_CASE("a segment clipped against a convex polygon is closed at the boundary")
	{
		// The unit square scaled to ten, listed one way round and then the
		// other, because nothing here may depend on the winding.
		const Point2F square[4] = { Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f),
			Point2F(10.0f, 10.0f), Point2F(0.0f, 10.0f) };
		const Point2F reversed[4] = { Point2F(0.0f, 10.0f),
			Point2F(10.0f, 10.0f), Point2F(10.0f, 0.0f), Point2F(0.0f, 0.0f) };

		// THE CASE THIS EXISTS FOR: corner to opposite corner, through the
		// whole interior, with both endpoints outside and every crossing
		// exactly at a vertex. Containment plus a proper crossing per edge
		// would answer false here, because no crossing is proper.
		CHECK(test_segment_convex_polygon(square,
			Point2F(-5.0f, -5.0f), Point2F(15.0f, 15.0f)));
		CHECK(test_segment_convex_polygon(square,
			Point2F(15.0f, 15.0f), Point2F(-5.0f, -5.0f)));
		CHECK(test_segment_convex_polygon(reversed,
			Point2F(-5.0f, -5.0f), Point2F(15.0f, 15.0f)));
		CHECK(test_segment_convex_polygon(reversed,
			Point2F(15.0f, 15.0f), Point2F(-5.0f, -5.0f)));

		// The other diagonal, and a segment that ends on a vertex.
		CHECK(test_segment_convex_polygon(square,
			Point2F(-5.0f, 15.0f), Point2F(15.0f, -5.0f)));
		CHECK(test_segment_convex_polygon(square,
			Point2F(-5.0f, -5.0f), Point2F(0.0f, 0.0f)));

		// Ordinary answers: a proper crossing, a segment wholly inside, one
		// wholly outside, and one that passes beside the square.
		CHECK(test_segment_convex_polygon(square,
			Point2F(5.0f, -5.0f), Point2F(5.0f, 15.0f)));
		CHECK(test_segment_convex_polygon(square,
			Point2F(2.0f, 2.0f), Point2F(8.0f, 8.0f)));
		CHECK_FALSE(test_segment_convex_polygon(square,
			Point2F(20.0f, 20.0f), Point2F(30.0f, 30.0f)));
		CHECK_FALSE(test_segment_convex_polygon(square,
			Point2F(-5.0f, 11.0f), Point2F(15.0f, 11.0f)));

		// The near miss: parallel to the diagonal, one unit past the corner,
		// which a vertex test with any slack in it would call a hit.
		CHECK_FALSE(test_segment_convex_polygon(square,
			Point2F(-5.0f, -4.0f), Point2F(-1.0f, 0.0f)));
		CHECK_FALSE(test_segment_convex_polygon(square,
			Point2F(-5.0f, 6.0f), Point2F(4.0f, 15.0f)));

		// THE BOUNDARY IS INSIDE, as it is for point_in_convex_polygon: a
		// segment grazing one vertex from outside touches the polygon at a
		// point, and a segment lying along an edge shares a whole edge with
		// it. Both are true, and the second is the collinear case the proper
		// primitive is contracted to refuse.
		CHECK(test_segment_convex_polygon(square,
			Point2F(-5.0f, 5.0f), Point2F(5.0f, -5.0f)));
		CHECK(test_segment_convex_polygon(square,
			Point2F(-5.0f, 0.0f), Point2F(15.0f, 0.0f)));
		CHECK(test_segment_convex_polygon(square,
			Point2F(3.0f, 10.0f), Point2F(7.0f, 10.0f)));

		// A polygon with no interior meets nothing, not even a segment lying
		// on it - signed_area's rule, and point_in_convex_polygon's.
		const Point2F flat[3] = { Point2F(0.0f, 0.0f), Point2F(5.0f, 0.0f),
			Point2F(10.0f, 0.0f) };
		CHECK_FALSE(test_segment_convex_polygon(flat,
			Point2F(-5.0f, 0.0f), Point2F(15.0f, 0.0f)));
		CHECK_FALSE(test_segment_convex_polygon(std::span<const Point2F>(),
			Point2F(-5.0f, 0.0f), Point2F(15.0f, 0.0f)));

		// And a NaN anywhere is false, for the reason test_AABB_AABB gives.
		const float nan = std::numeric_limits<float>::quiet_NaN();
		CHECK_FALSE(test_segment_convex_polygon(square,
			Point2F(nan, 5.0f), Point2F(5.0f, 15.0f)));
		const Point2F poisoned[4] = { Point2F(0.0f, 0.0f), Point2F(10.0f, nan),
			Point2F(10.0f, 10.0f), Point2F(0.0f, 10.0f) };
		CHECK_FALSE(test_segment_convex_polygon(poisoned,
			Point2F(5.0f, -5.0f), Point2F(5.0f, 15.0f)));
	}
	TEST_CASE("the closest point on a triangle is the point inside, a vertex or an edge projection")
	{
		Triangle t(Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f), Point2F(0.0f, 10.0f));
		Point2F t0 = t.point_0();
		Point2F t1 = t.point_1();
		Point2F t2 = t.point_2();
		Point2F closest;

		Point2F p = Point2F(5.0f, 5.0f);
		CHECK(closest_pt_point_triangle(p, t0, t1, t2) == p);

		p = Point2F(15.0f, 15.0f);
		closest = closest_pt_point_triangle(p, t0, t1, t2);
		CHECK(closest == Point2F(5.0f, 5.0f));

		p = Point2F(-5.0f, -5.0f);
		closest = closest_pt_point_triangle(p, t0, t1, t2);
		CHECK(closest == Point2F(0.0f, 0.0f));

		p = Point2F(5.0f, -5.0f);
		closest = closest_pt_point_triangle(p, t0, t1, t2);
		CHECK(closest == Point2F(5.0f, 0.0f));
	}
	TEST_CASE("the closest point on a segment clamps its parameter to the ends")
	{
		Segment s(Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f));
		Point2F s0 = s.point_0;
		Point2F s1 = s.point_1;
		Point2F closest;
		float t;

		Point2F p = Point2F(5.0f, 5.0f);
		closest_pt_point_segment(p, s0, s1, t, closest);
		CHECK(closest == Point2F(5.0f, 0.0f));
		CHECK(t == 0.5f);

		p = Point2F(15.0f, 5.0f);
		closest_pt_point_segment(p, s0, s1, t, closest);
		CHECK(closest == Point2F(10.0f, 0.0f));
		CHECK(t == 1.0f);

		p = Point2F(-5.0f, 5.0f);
		closest_pt_point_segment(p, s0, s1, t, closest);
		CHECK(closest == Point2F(0.0f, 0.0f));
		CHECK(t == 0.0f);

		p = Point2F(5.0f, -5.0f);
		closest_pt_point_segment(p, s0, s1, t, closest);
		CHECK(closest == Point2F(5.0f, 0.0f));
		CHECK(t == 0.5f);
	}
	TEST_CASE("the closest point on an axis-aligned OBB matches the AABB answer")
	{
		// An axis-aligned OBB spanning (-5,-5) to (5,5), so every answer
		// can be checked against the AABB result.
		OBB b(Point2F::zero, Vector2F::direction_right,
			Vector2F::direction_down, Vector2F(5.0f, 5.0f));
		Point2F q;

		// inside the box: the closest point is the point itself
		closest_pt_point_OBB(Point2F(1.0f, 2.0f), b, q);
		CHECK(q == Point2F(1.0f, 2.0f));

		// outside along +x only: clamps on x, keeps y
		closest_pt_point_OBB(Point2F(10.0f, 2.0f), b, q);
		CHECK(q == Point2F(5.0f, 2.0f));

		// outside along -y only
		closest_pt_point_OBB(Point2F(0.0f, -10.0f), b, q);
		CHECK(q == Point2F(0.0f, -5.0f));

		// past a corner: clamps on both axes
		closest_pt_point_OBB(Point2F(10.0f, 10.0f), b, q);
		CHECK(q == Point2F(5.0f, 5.0f));

		// exactly on a face
		closest_pt_point_OBB(Point2F(5.0f, 0.0f), b, q);
		CHECK(q == Point2F(5.0f, 0.0f));
	}
	TEST_CASE("the closest point on a rotated OBB lies on the rotated faces")
	{
		// A square rotated 45 degrees - a diamond with vertices at
		// (+-5*sqrt2, 0) and (0, +-5*sqrt2). Here the OBB answer differs
		// from the AABB answer, which is the whole point of the routine.
		OBB b(Point2F::zero, Vector2F::direction_down_right,
			Vector2F::direction_down_left, Vector2F(5.0f, 5.0f));
		Point2F q;

		const float half_diagonal = 5.0f * std::sqrt(2.0f);

		// inside
		closest_pt_point_OBB(Point2F(1.0f, 1.0f), b, q);
		CHECK(are_equal(q.x, 1.0f));
		CHECK(are_equal(q.y, 1.0f));

		// straight out along +x lands on the vertex
		closest_pt_point_OBB(Point2F(20.0f, 0.0f), b, q);
		CHECK(are_equal(q.x, half_diagonal));
		CHECK(are_equal(q.y, 0.0f));

		// out along the diagonal lands on an edge midpoint, NOT on the
		// bounding-box corner (half_diagonal, half_diagonal)
		closest_pt_point_OBB(Point2F(10.0f, 10.0f), b, q);
		CHECK(are_equal(q.x, half_diagonal / 2.0f));
		CHECK(are_equal(q.y, half_diagonal / 2.0f));
	}
	TEST_CASE("circle AABB overloads consistently reject contained nonfinite geometry")
	{
		// Both overloads answer false for a non-finite circle or box, and the
		// one with an out-parameter leaves it untouched when it does.
		const RectangleF box(0.0f, 0.0f, 20.0f, 20.0f);
		const Circle circle(Point2F(10.0f, 10.0f), 1.0f);
		const Point2F untouched(-7.0f, -8.0f);

		for (const float poison : { std::numeric_limits<float>::quiet_NaN(),
			std::numeric_limits<float>::infinity(),
			-std::numeric_limits<float>::infinity() })
		{
			for (const Circle& invalid : { Circle(Point2F(poison, 10.0f), 1.0f),
				Circle(Point2F(10.0f, poison), 1.0f),
				Circle(Point2F(10.0f, 10.0f), poison) })
			{
				Point2F closest = untouched;
				CHECK_FALSE(test_circle_AABB(invalid, box));
				CHECK_FALSE(test_circle_AABB(invalid, box, closest));
				CHECK(closest == untouched);
			}

			for (const RectangleF& invalid : { RectangleF(poison, 0.0f, 20.0f, 20.0f),
				RectangleF(0.0f, poison, 20.0f, 20.0f),
				RectangleF(0.0f, 0.0f, poison, 20.0f),
				RectangleF(0.0f, 0.0f, 20.0f, poison) })
			{
				Point2F closest = untouched;
				CHECK_FALSE(test_circle_AABB(circle, invalid));
				CHECK_FALSE(test_circle_AABB(circle, invalid, closest));
				CHECK(closest == untouched);
			}
		}

		// A finite circle inside the box intersects it, and a negative
		// radius does not.
		Point2F closest;
		CHECK(test_circle_AABB(circle, box));
		CHECK(test_circle_AABB(circle, box, closest));
		CHECK(closest == circle.center());
		CHECK_FALSE(test_circle_AABB(Circle(Point2F(10.0f, 10.0f), -1.0f), box));
	}
	TEST_CASE("segment, triangle, circle, and convex polygon predicates stay accurate at extremes")
	{
		// F002: tilted long-vs-short segments near an endpoint must not suffer
		// float32 catastrophic cancellation.
		float t = 0.0f;
		Point2F intersection;
		CHECK_FALSE(test_2D_segment_segment(
			Point2F(0.0f, 0.0f), Point2F(1000.0f, 700.0f),
			Point2F(999.98f, 700.135f), Point2F(1000.12f, 699.935f),
			t, intersection));

		// F006: collinear and large finite triangles return accurate finite points.
		const Point2F collinear_closest = closest_pt_point_triangle(
			Point2F(439.98691f, 142.95522f),
			Point2F(440.50577f, 143.54544f),
			Point2F(431.80655f, 133.64954f),
			Point2F(423.10736f, 123.75365f));
		CHECK(Vector2F::distance(collinear_closest, Point2F(439.98691f, 142.95522f)) < 0.01f);

		const Point2F large_closest = closest_pt_point_triangle(
			Point2F(3.0e9f, 3.0e9f),
			Point2F(0.0f, 0.0f), Point2F(1.0e10f, 0.0f), Point2F(0.0f, 1.0e10f));
		CHECK(std::isfinite(large_closest.x));
		CHECK(std::isfinite(large_closest.y));
		CHECK(large_closest.x == doctest::Approx(3.0e9f));
		CHECK(large_closest.y == doctest::Approx(3.0e9f));

		// F007: test_circle_AABB rejects negative-extent boxes without writing p.
		const Point2F untouched(-7.0f, -8.0f);
		Point2F closest_box = untouched;
		CHECK_FALSE(test_circle_AABB(
			Circle(Point2F(5.0f, 5.0f), 0.0f),
			RectangleF(10.0f, 10.0f, -5.0f, -5.0f),
			closest_box));
		CHECK(closest_box == untouched);

		// F008: large finite radii do not overflow to +inf <= +inf (true).
		CHECK_FALSE(test_circle_circle(
			Circle(Point2F(0.0f, 0.0f), 1.0e20f),
			Circle(Point2F(1.0e30f, 0.0f), 1.0e20f)));
		Point2F tri_closest = untouched;
		CHECK_FALSE(test_circle_triangle(
			Circle(Point2F(1.0e30f, 0.0f), 1.0e20f),
			Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f), Point2F(0.0f, 10.0f),
			tri_closest));

		// F009: non-finite vertices/segments return false, large finite polygons
		// remain exact in double, and overflowing/disjoint edge clips return false.
		const float nan = std::numeric_limits<float>::quiet_NaN();
		const float inf = std::numeric_limits<float>::infinity();
		const Point2F huge_tri[3] = {
			Point2F(0.0f, 0.0f), Point2F(1.0e20f, 0.0f), Point2F(0.0f, 1.0e20f) };
		CHECK(test_segment_convex_polygon(
			huge_tri, Point2F(-1.0f, -1.0f), Point2F(1.0f, 1.0f)));
		CHECK_FALSE(test_segment_convex_polygon(
			huge_tri, Point2F(-10.0f, -10.0f), Point2F(-1.0f, -1.0f)));
		const Point2F small_tri[3] = {
			Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f), Point2F(0.0f, 10.0f) };
		const Point2F inf_tri[3] = {
			Point2F(0.0f, 0.0f), Point2F(inf, 0.0f), Point2F(0.0f, 10.0f) };
		const Point2F nan_tri[3] = {
			Point2F(0.0f, 0.0f), Point2F(nan, 0.0f), Point2F(0.0f, 10.0f) };
		CHECK_FALSE(test_segment_convex_polygon(
			inf_tri, Point2F(-1.0f, -1.0f), Point2F(1.0f, 1.0f)));
		CHECK_FALSE(test_segment_convex_polygon(
			nan_tri, Point2F(-1.0f, -1.0f), Point2F(1.0f, 1.0f)));
		CHECK_FALSE(test_segment_convex_polygon(
			small_tri, Point2F(inf, 0.0f), Point2F(1.0f, 1.0f)));
		CHECK_FALSE(test_segment_convex_polygon(
			small_tri, Point2F(nan, 0.0f), Point2F(1.0f, 1.0f)));
		CHECK_FALSE(test_segment_convex_polygon(
			small_tri, Point2F(100.0f, -2.0e37f), Point2F(100.0f, 2.0e37f)));
		CHECK_FALSE(test_segment_convex_polygon(
			small_tri, Point2F(100.0f, -1.0e38f), Point2F(100.0f, 1.0e38f)));
		CHECK_FALSE(test_segment_convex_polygon(
			small_tri,
			Point2F(-1.0e37f, 1.0e37f + 1.0e32f),
			Point2F(1.0e37f, -1.0e37f + 1.0e32f)));
	}

	TEST_CASE("triangle, polygon, segment-AABB, and closest-segment handle non-finite and extreme inputs")
	{
		const float nan = std::numeric_limits<float>::quiet_NaN();
		const float inf = std::numeric_limits<float>::infinity();
		const Point2F untouched(-7.0f, -8.0f);

		// F002: test_circle_triangle rejects NaN/Inf vertices without writing p.
		Point2F tri_closest = untouched;
		CHECK_FALSE(test_circle_triangle(Circle(Point2F(5.0f, 0.0f), 1.0f),
			Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f), Point2F(nan, nan), tri_closest));
		CHECK(tri_closest == untouched);
		CHECK_FALSE(test_circle_triangle(Circle(Point2F(-1.0f, -1.0f), 2.0f),
			Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f), Point2F(0.0f, inf), tri_closest));
		CHECK(tri_closest == untouched);
		const Point2F nan_pt = closest_pt_point_triangle(
			Point2F(5.0f, 0.0f), Point2F(5.0f, 0.0f), Point2F(nan, nan), Point2F(nan, nan));
		CHECK(std::isnan(nan_pt.x));
		CHECK(std::isnan(nan_pt.y));

		// F005: point_in_convex_polygon rejects +Inf vertex and succeeds in huge finite triangle.
		const Point2F inf_tri[3] = {
			Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f), Point2F(1.0f, inf) };
		CHECK_FALSE(point_in_convex_polygon(inf_tri, Point2F(2.0f, 5.0f)));
		const Point2F huge_tri[3] = {
			Point2F(0.0f, 0.0f), Point2F(1.0e20f, 0.0f), Point2F(0.0f, 1.0e20f) };
		CHECK(point_in_convex_polygon(huge_tri, Point2F(1.0e19f, 1.0e19f)));

		// F007: test_segment_AABB survives extreme segments and rejects negative-extent boxes.
		CHECK(test_segment_AABB(Point2F(5.0f, 5.0f), Point2F(1.0e20f, 1.0e20f),
			RectangleF(0.0f, 0.0f, 10.0f, 10.0f)));
		CHECK(test_segment_AABB(Point2F(2.0e38f + 5.0f, 5.0f), Point2F(2.0e38f + 5.0f, 5.0f),
			RectangleF(2.0e38f, 0.0f, 10.0f, 10.0f)));
		CHECK_FALSE(test_segment_AABB(Point2F(0.0f, 15.0f), Point2F(20.0f, 15.0f),
			RectangleF(10.0f, 10.0f, -2.0f, 10.0f)));

		// F011: closest_pt_point_segment avoids float32 overflow on long finite segments.
		float t = 0.0f;
		Point2F d;
		closest_pt_point_segment(Point2F(5.0e19f, 0.0f), Point2F(0.0f, 0.0f),
			Point2F(1.0e20f, 0.0f), t, d);
		CHECK(t == doctest::Approx(0.5f));
		CHECK(d.x == doctest::Approx(5.0e19f));
		CHECK(d.y == doctest::Approx(0.0f));
	}
}
