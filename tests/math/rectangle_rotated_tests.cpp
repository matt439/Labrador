#include <doctest/doctest.h>

#include "engine/math/intersects.h"
#include "engine/math/rectangle_rotated.h"
#include "engine/math/scalar.h"
#include "engine/math/segment.h"
#include "engine/math/vector2f.h"

#include <limits>
#include <stdexcept>

using namespace labrador;

TEST_SUITE("RectangleRotated")
{
	TEST_CASE("a rotated rectangle can actually be rotated")
	{
		// set_x_axis validates against the unchanged y_axis_ and
		// set_y_axis against the unchanged x_axis_, so neither can turn the
		// rectangle on its own, whichever is called first. Both refuse,
		// correctly; set_axes is the one that turns.
		RectangleRotated r(Point2F(0.0f, 0.0f), Vector2F::direction_right,
			Vector2F::direction_down, Vector2F(10.0f, 5.0f));

		const float turn = pi / 6.0f;
		const Vector2F x = Vector2F::unit_vec_from_angle(turn);

		// Setting one axis at a time, in either order, throws - that is
		// what it is for.
		CHECK_THROWS_AS(r.set_x_axis(x), std::invalid_argument);
		CHECK_THROWS_AS(r.set_y_axis(Vector2F::normal(x)),
			std::invalid_argument);

		r.set_axes(x, Vector2F::normal(x));

		CHECK(are_equal(r.angle(), turn));
		CHECK(r.is_valid());

		// A non-orthogonal pair is refused, and refused transactionally.
		const RectangleRotated before = r;
		CHECK_THROWS_AS(r.set_axes(Vector2F::direction_right,
			Vector2F(1.0f, 1.0f)), std::invalid_argument);
		CHECK(r == before);
	}
	TEST_CASE("a degenerate rotated rectangle answers contains(), it does not throw")
	{
		// Quad's constructor rejects four coincident points, so a contains()
		// that went through a Quad would make a bool predicate on a
		// default-constructed RectangleRotated throw, naming a type the
		// caller never mentioned. A shape with no interior contains
		// nothing, which is what every other degenerate shape in the
		// library says.
		const RectangleRotated degenerate;

		CHECK_NOTHROW(point_rectangle_rotated_intersect(Point2F(1.0f, 1.0f), degenerate));
		CHECK_FALSE(point_rectangle_rotated_intersect(Point2F(1.0f, 1.0f), degenerate));
		CHECK_FALSE(point_rectangle_rotated_intersect(Point2F::zero, degenerate));

		// A real one is unaffected, boundary included.
		const RectangleRotated real(Point2F(0.0f, 0.0f),
			Vector2F::direction_right, Vector2F::direction_down,
			Vector2F(10.0f, 5.0f));

		CHECK(point_rectangle_rotated_intersect(Point2F::zero, real));
		CHECK(point_rectangle_rotated_intersect(Point2F(9.9f, 4.9f), real));
		CHECK(point_rectangle_rotated_intersect(Point2F(10.0f, 5.0f), real));
		CHECK_FALSE(point_rectangle_rotated_intersect(Point2F(10.1f, 0.0f), real));
	}
	TEST_CASE("a rotated rectangle's angle keeps its sign")
	{
		// angle_between is an acos, so its range is [0, pi] and a
		// rectangle turned one way would report the same number as its
		// mirror image. Nothing could rebuild the orientation from it.
		const Vector2F hw(10.0f, 5.0f);

		const float turn = pi / 6.0f;
		const Vector2F x_pos = Vector2F::unit_vec_from_angle(turn);
		const RectangleRotated positive(Point2F(0.0f, 0.0f), x_pos,
			Vector2F::normal(x_pos), hw);

		const Vector2F x_neg = Vector2F::unit_vec_from_angle(-turn);
		const RectangleRotated negative(Point2F(0.0f, 0.0f), x_neg,
			Vector2F::normal(x_neg), hw);

		CHECK(are_equal(positive.angle(), turn));
		CHECK(are_equal(negative.angle(), -turn));
		CHECK(positive.angle() != negative.angle());

		// An unrotated rectangle is still zero.
		const RectangleRotated flat(Point2F(0.0f, 0.0f),
			Vector2F::direction_right, Vector2F::direction_down, hw);

		CHECK(are_equal(flat.angle(), 0.0f));
	}
	TEST_CASE("a rotated rectangle built from a segment is centred on it with unit axes")
	{
		// The (Segment, thickness) overload turns a line into a thick
		// shape. Segment::direction() is un-normalised, so taking it as a
		// unit vector would throw for every segment not exactly 1 unit long.
		const float thickness = 2.0f;
		Segment s(Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f));
		RectangleRotated rr(s, thickness);

		CHECK(rr.is_valid());

		// centre is the segment midpoint
		CHECK(are_equal(rr.center().x, 5.0f));
		CHECK(are_equal(rr.center().y, 0.0f));

		// x axis runs along the segment and is a unit vector
		CHECK(are_equal(rr.x_axis().length(), 1.0f));
		CHECK(are_equal(rr.y_axis().length(), 1.0f));
		CHECK(are_equal(rr.x_axis().x, 1.0f));
		CHECK(are_equal(rr.x_axis().y, 0.0f));

		// half extents: half the length plus the thickness along the
		// segment, the thickness across it
		CHECK(are_equal(rr.half_x_width(),
			5.0f + thickness));
		CHECK(are_equal(rr.half_y_width(),
			thickness));

		// a diagonal segment stays valid and picks up the right angle
		Segment diagonal(Point2F(0.0f, 0.0f), Point2F(10.0f, 10.0f));
		RectangleRotated rr_diagonal(diagonal, 1.0f);
		CHECK(rr_diagonal.is_valid());
		CHECK(are_equal(rr_diagonal.x_axis().length(),
			1.0f));
	}
	TEST_CASE("a rotated rectangle rejects degenerate axes and extents")
	{
		// is_valid() consults edges_valid(), which reads points_, so the
		// corners must be computed before validation for these degenerate
		// cases to be refused.

		// zero-length segment: no direction, so no valid axes
		Segment degenerate(Point2F(3.0f, 3.0f), Point2F(3.0f, 3.0f));
		CHECK_THROWS_AS([&] { RectangleRotated rr(degenerate, 1.0f); }(), std::invalid_argument);

		// zero half extents
		CHECK_THROWS_AS([&] { RectangleRotated rr(Point2F::zero,
				Vector2F::direction_right, Vector2F::direction_down,
				Vector2F::zero); }(), std::invalid_argument);

		// non-perpendicular axes
		CHECK_THROWS_AS([&] { RectangleRotated rr(Point2F::zero,
				Vector2F::direction_right, Vector2F::direction_down_right,
				Vector2F(5.0f, 5.0f)); }(), std::invalid_argument);
	}
	TEST_CASE("a rejected RectangleRotated setter leaves the rectangle as it was")
	{
		// A rejected setter argument must leave the rectangle untouched.
		RectangleRotated rr(Point2F::zero, Vector2F::direction_right,
			Vector2F::direction_down, Vector2F(5.0f, 5.0f));

		CHECK_THROWS_AS([&] { rr.set_half_x_width(-1.0f); }(), std::invalid_argument);
		CHECK(are_equal(rr.half_x_width(), 5.0f));
		CHECK(rr.is_valid());

		CHECK_THROWS_AS([&] { rr.set_half_y_width(-1.0f); }(), std::invalid_argument);
		CHECK(are_equal(rr.half_y_width(), 5.0f));
		rr.set_half_y_width(3.0f);
		CHECK(are_equal(rr.half_y_width(), 3.0f));
		rr.set_half_y_width(5.0f);
		CHECK(rr.is_valid());

		CHECK_THROWS_AS([&] { rr.set_half_extents(Vector2F(0.0f, 0.0f)); }(), std::invalid_argument);
		CHECK(are_equal(rr.half_x_width(), 5.0f));
		CHECK(are_equal(rr.half_y_width(), 5.0f));

		CHECK_THROWS_AS([&] { rr.set_x_axis(Vector2F::direction_down_right); }(), std::invalid_argument);
		CHECK(are_equal(rr.x_axis().x, 1.0f));
		CHECK(rr.is_valid());

		CHECK_THROWS_AS([&] { rr.inflate(-10.0f); }(), std::invalid_argument);
		CHECK(are_equal(rr.half_x_width(), 5.0f));
		CHECK(rr.is_valid());

		// a valid inflate still works, and keeps the corner cache in sync
		rr.inflate(1.0f);
		CHECK(are_equal(rr.half_x_width(), 6.0f));
		CHECK(are_equal(rr.point_2().x, 6.0f));
		CHECK(rr.is_valid());

		// NaN extents are rejected without corrupting state
		const float nan = std::numeric_limits<float>::quiet_NaN();
		CHECK_THROWS_AS([&] { rr.set_half_extents(Vector2F(nan, 2.0f)); }(), std::invalid_argument);
		CHECK_THROWS_AS([&] { rr.set_half_x_width(nan); }(), std::invalid_argument);
		CHECK_THROWS_AS([&] { rr.set_half_y_width(nan); }(), std::invalid_argument);
		CHECK_THROWS_AS([&] { rr.inflate(nan); }(), std::invalid_argument);
		CHECK(rr.is_valid());

		// F003: +inf extents, overflowed inflate, and non-finite center/offset are rejected.
		const float inf = std::numeric_limits<float>::infinity();
		CHECK_THROWS_AS([&] { rr.set_half_extents(Vector2F(inf, 2.0f)); }(), std::invalid_argument);
		CHECK_THROWS_AS([&] { rr.set_half_x_width(inf); }(), std::invalid_argument);
		CHECK_THROWS_AS([&] { rr.set_half_y_width(inf); }(), std::invalid_argument);
		CHECK_THROWS_AS([&] { rr.inflate(std::numeric_limits<float>::max()); }(), std::invalid_argument);
		CHECK_THROWS_AS([&] { rr.set_center(Point2F(nan, 0.0f)); }(), std::invalid_argument);
		CHECK_THROWS_AS([&] { rr.set_center(Point2F(inf, 0.0f)); }(), std::invalid_argument);
		CHECK_THROWS_AS([&] { rr.offset(Vector2F(nan, 0.0f)); }(), std::invalid_argument);
		CHECK_THROWS_AS([&] { rr.offset(Vector2F(inf, 0.0f)); }(), std::invalid_argument);
		CHECK(rr.is_valid());

		// F004: collapsed zero-length edges at large world coordinates are rejected.
		CHECK_THROWS_AS([&] {
			RectangleRotated collapsed(Point2F(1.0e7f, 0.0f),
				Vector2F::direction_right, Vector2F::direction_down,
				Vector2F(0.1f, 1.0f));
		}(), std::invalid_argument);

		// F009: mutators also reject collapsing a valid rectangle to zero-length edges.
		RectangleRotated small(Point2F(0.0f, 0.0f),
			Vector2F::direction_right, Vector2F::direction_down,
			Vector2F(0.1f, 1.0f));
		CHECK_THROWS_AS([&] { small.set_center(Point2F(1.0e7f, 0.0f)); }(), std::invalid_argument);
		CHECK_THROWS_AS([&] { small.offset(Vector2F(1.0e7f, 0.0f)); }(), std::invalid_argument);
		CHECK(small.is_valid());

		RectangleRotated far(Point2F(1.0e7f, 0.0f),
			Vector2F::direction_right, Vector2F::direction_down,
			Vector2F(10.0f, 10.0f));
		CHECK_THROWS_AS([&] { far.set_half_x_width(0.1f); }(), std::invalid_argument);
		CHECK_THROWS_AS([&] { far.set_half_extents(Vector2F(0.1f, 10.0f)); }(), std::invalid_argument);
		CHECK_THROWS_AS([&] { far.inflate(-9.9f); }(), std::invalid_argument);
		CHECK(far.is_valid());
	}

	TEST_CASE("from_angle and set_angle use clockwise y-down axes and validate inputs")
	{
		const float quarter = pi_over_2;
		RectangleRotated rect = RectangleRotated::from_angle(
			Point2F(10.0f, 20.0f), 40.0f, 10.0f, 0.0f);
		CHECK(rect.is_valid());
		CHECK(rect.center() == Point2F(10.0f, 20.0f));
		CHECK(rect.half_extents() == Vector2F(20.0f, 5.0f));
		CHECK(rect.x_axis().x == doctest::Approx(1.0f));
		CHECK(rect.x_axis().y == doctest::Approx(0.0f));
		CHECK(rect.y_axis().x == doctest::Approx(0.0f));
		CHECK(rect.y_axis().y == doctest::Approx(1.0f));

		rect.set_angle(quarter);
		CHECK(rect.x_axis().x == doctest::Approx(0.0f).epsilon(1.0e-5f));
		CHECK(rect.x_axis().y == doctest::Approx(1.0f).epsilon(1.0e-5f));
		CHECK(rect.y_axis().x == doctest::Approx(-1.0f).epsilon(1.0e-5f));
		CHECK(rect.y_axis().y == doctest::Approx(0.0f).epsilon(1.0e-5f));
		CHECK(rect.angle() == doctest::Approx(quarter).epsilon(1.0e-5f));

		const float nan = std::numeric_limits<float>::quiet_NaN();
		CHECK_THROWS_AS(RectangleRotated::from_angle(
			Point2F(0.0f, 0.0f), 10.0f, 10.0f, nan), std::invalid_argument);
		CHECK_THROWS_AS(RectangleRotated::from_angle(
			Point2F(0.0f, 0.0f), 0.0f, 10.0f, 0.0f), std::invalid_argument);
		CHECK_THROWS_AS(rect.set_angle(nan), std::invalid_argument);
		CHECK(rect.is_valid());
	}
}
