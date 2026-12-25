#include <doctest/doctest.h>

#include "engine/math/intersects.h"
#include "engine/math/quad.h"
#include "engine/math/rectanglef.h"
#include "engine/math/vector2f.h"

#include <initializer_list>
#include <limits>
#include <stdexcept>

using namespace labrador;

TEST_SUITE("Quad")
{
	TEST_CASE("a rejected Quad setter leaves the quad as it was")
	{
		// The sibling of "a rejected RectangleRotated setter leaves the
		// rectangle as it was". A setter that assigned first and validated
		// afterwards would keep the rejected point - and because is_valid()
		// is a convexity test over all four points, the quad would then be
		// stuck: every later setter would reject the shape it had been left
		// in, so it could not be repaired through its own API.
		Quad q(Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f),
			Point2F(10.0f, 10.0f), Point2F(0.0f, 10.0f));
		const Quad before = q;

		// Pushing point 1 through the far diagonal makes a dart.
		CHECK_THROWS_AS(q.set_point_1(Point2F(5.0f, 5.0f)),
			std::invalid_argument);
		CHECK(q == before);

		// Still usable afterwards: the object was not left corrupt.
		q.set_point_1(Point2F(20.0f, 0.0f));
		CHECK(q.point_1() == Point2F(20.0f, 0.0f));
		CHECK(quad_point_intersect(q, Point2F(5.0f, 5.0f)));
	}
	TEST_CASE("every Quad setter refuses a dart and accepts a convex move")
	{
		// The centre of the square lies on both diagonals, so moving any one
		// corner there leaves a quad that is not strictly convex.
		const Quad square(Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f),
			Point2F(10.0f, 10.0f), Point2F(0.0f, 10.0f));
		const Point2F centre(5.0f, 5.0f);

		Quad q = square;
		CHECK_THROWS_AS(q.set_point_0(centre), std::invalid_argument);
		CHECK_THROWS_AS(q.set_point_2(centre), std::invalid_argument);
		CHECK_THROWS_AS(q.set_point_3(centre), std::invalid_argument);
		CHECK(q == square);

		q.set_point_0(Point2F(-10.0f, 0.0f));
		CHECK(q.point_0() == Point2F(-10.0f, 0.0f));
		q.set_point_2(Point2F(20.0f, 10.0f));
		CHECK(q.point_2() == Point2F(20.0f, 10.0f));
		q.set_point_3(Point2F(0.0f, 20.0f));
		CHECK(q.point_3() == Point2F(0.0f, 20.0f));
	}
	TEST_CASE("a Quad must be convex, not merely non-self-intersecting")
	{
		// A dart: the square with one corner pushed back through the
		// opposite diagonal. No two of its edges cross, so the old
		// simplicity test accepted it - and then the separating-axis
		// theorem, which only decides convex shapes, produced a confident
		// wrong manifold for it.
		CHECK_THROWS_AS(Quad(Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f),
			Point2F(2.0f, 2.0f), Point2F(0.0f, 10.0f)),
			std::invalid_argument);

		// A bowtie, whose edges cross.
		CHECK_THROWS_AS(Quad(Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f),
			Point2F(0.0f, 10.0f), Point2F(10.0f, 10.0f)),
			std::invalid_argument);

		// Degenerate: three points on a line, and a repeated vertex. Both
		// put a zero on one side of a diagonal, and a zero is not strictly
		// opposite anything.
		CHECK_THROWS_AS(Quad(Point2F(0.0f, 0.0f), Point2F(5.0f, 0.0f),
			Point2F(10.0f, 0.0f), Point2F(0.0f, 10.0f)),
			std::invalid_argument);
		CHECK_THROWS_AS(Quad(Point2F(0.0f, 0.0f), Point2F(0.0f, 0.0f),
			Point2F(10.0f, 10.0f), Point2F(0.0f, 10.0f)),
			std::invalid_argument);

		// Convex quads are still fine, wound either way.
		CHECK_NOTHROW(Quad(Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f),
			Point2F(10.0f, 10.0f), Point2F(0.0f, 10.0f)));
		CHECK_NOTHROW(Quad(Point2F(0.0f, 10.0f), Point2F(10.0f, 10.0f),
			Point2F(10.0f, 0.0f), Point2F(0.0f, 0.0f)));
	}
	TEST_CASE("a Quad's points are its four corners in point order")
	{
		const Quad q(Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f),
			Point2F(12.0f, 8.0f), Point2F(-2.0f, 8.0f));
		REQUIRE(q.points().size() == 4u);
		CHECK(q.points()[0] == q.point_0());
		CHECK(q.points()[1] == q.point_1());
		CHECK(q.points()[2] == q.point_2());
		CHECK(q.points()[3] == q.point_3());

		Quad moved = q;
		moved.offset(Vector2F(1.0f, 2.0f));
		CHECK(moved.points()[2] == Point2F(13.0f, 10.0f));
	}
	TEST_CASE("a point is in a Quad up to and including its boundary")
	{
		// Either winding, and the diagonal the triangles would split on is
		// inside like any other interior line.
		const Quad clockwise(Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f),
			Point2F(10.0f, 10.0f), Point2F(0.0f, 10.0f));
		const Quad anticlockwise(Point2F(0.0f, 10.0f), Point2F(10.0f, 10.0f),
			Point2F(10.0f, 0.0f), Point2F(0.0f, 0.0f));
		for (const Quad& q : { clockwise, anticlockwise })
		{
			CHECK(quad_point_intersect(q, Point2F(5.0f, 5.0f)));
			CHECK(quad_point_intersect(q, Point2F(2.0f, 2.0f)));
			CHECK(quad_point_intersect(q, Point2F(10.0f, 4.0f)));
			CHECK(quad_point_intersect(q, Point2F(0.0f, 0.0f)));
			CHECK_FALSE(quad_point_intersect(q, Point2F(10.5f, 4.0f)));
			CHECK_FALSE(quad_point_intersect(q, Point2F(-1.0f, -1.0f)));
		}
	}
	TEST_CASE("Quad rejects infinite and NaN vertices in constructors and setters")
	{
		const float inf = std::numeric_limits<float>::infinity();
		const float nan = std::numeric_limits<float>::quiet_NaN();
		CHECK_THROWS_AS(Quad(Point2F(0.0f, 0.0f), Point2F(10.0f, 1.0f),
			Point2F(11.0f, 10.0f), Point2F(0.0f, inf)), std::invalid_argument);
		CHECK_THROWS_AS(Quad(Point2F(0.0f, 0.0f), Point2F(10.0f, 1.0f),
			Point2F(11.0f, 10.0f), Point2F(0.0f, -inf)), std::invalid_argument);
		Quad q(RectangleF(0.0f, 0.0f, 10.0f, 10.0f));
		CHECK_THROWS_AS(q.set_point_3(Point2F(0.0f, inf)), std::invalid_argument);
		CHECK_THROWS_AS(q.set_point_1(Point2F(nan, 0.0f)), std::invalid_argument);
		CHECK(q.is_valid());
	}
}
