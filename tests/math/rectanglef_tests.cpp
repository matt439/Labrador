#include <doctest/doctest.h>

#include "engine/math/quad.h"
#include "engine/math/rectanglef.h"
#include "engine/math/triangle.h"
#include "engine/math/vector2f.h"

#include <cmath>
#include <limits>

using namespace labrador;

TEST_SUITE("RectangleF")
{
	TEST_CASE("bounding_box_of is the one extremal fold")
	{
		const Point2F points[4] = { Point2F(3.0f, -2.0f),
			Point2F(-1.0f, 5.0f), Point2F(7.0f, 1.0f),
			Point2F(2.0f, 4.0f) };

		const RectangleF box = RectangleF::bounding_box_of(points);

		CHECK(box.left() == -1.0f);
		CHECK(box.top() == -2.0f);
		CHECK(box.right() == 7.0f);
		CHECK(box.bottom() == 5.0f);

		// Every shape that has one agrees with it.
		const Triangle tri(Point2F(3.0f, -2.0f), Point2F(-1.0f, 5.0f),
			Point2F(7.0f, 1.0f));
		const Point2F three[3] = { tri.point_0(), tri.point_1(),
			tri.point_2() };
		CHECK(tri.bounding_box() == RectangleF::bounding_box_of(three));

		const Quad q(Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f),
			Point2F(10.0f, 10.0f), Point2F(0.0f, 10.0f));
		CHECK(q.bounding_box() == RectangleF(0.0f, 0.0f, 10.0f, 10.0f));

		// A single point is a box with no extent, and nothing at all is
		// zero rather than a guess.
		const Point2F one[1] = { Point2F(4.0f, 9.0f) };
		CHECK(RectangleF::bounding_box_of(one) ==
			RectangleF(4.0f, 9.0f, 0.0f, 0.0f));
		CHECK(RectangleF::bounding_box_of({}) == RectangleF::zero);
	}

	TEST_CASE("set_width and set_height change one extent and keep the top left")
	{
		RectangleF rectangle(3.0f, 4.0f, 10.0f, 20.0f);

		rectangle.set_width(7.5f);
		CHECK(rectangle == RectangleF(3.0f, 4.0f, 7.5f, 20.0f));

		rectangle.set_height(2.5f);
		CHECK(rectangle == RectangleF(3.0f, 4.0f, 7.5f, 2.5f));
		CHECK(rectangle.right() == 10.5f);
		CHECK(rectangle.bottom() == 6.5f);
	}

	TEST_CASE("from_center builds a rectangle from its centre and half-extents")
	{
		const RectangleF rect = RectangleF::from_center(
			Vector2F(10.0f, 20.0f), 3.0f, 5.0f);
		CHECK(rect == RectangleF(7.0f, 15.0f, 6.0f, 10.0f));
		CHECK(rect.center() == Vector2F(10.0f, 20.0f));
	}

	TEST_CASE("contains and inflate reject negative, non-finite, and overflowing inputs")
	{
		CHECK_FALSE(RectangleF(0.0f, 0.0f, 10.0f, 10.0f).contains(RectangleF(5.0f, 5.0f, -1.0f, 1.0f)));
		CHECK_FALSE(RectangleF(0.0f, 0.0f, 1.0e8f, 10.0f).contains(RectangleF(1.0e8f, 0.0f, 1.0f, 10.0f)));
		CHECK_FALSE(RectangleF(0.0f, 0.0f, 3.0e38f, 10.0f).contains(RectangleF(3.0e38f, 0.0f, 1.0e38f, 10.0f)));

		RectangleF box(2.0f, 3.0f, 10.0f, 20.0f);
		box.inflate(-2.0f);
		CHECK(box == RectangleF(2.0f, 3.0f, 10.0f, 20.0f));
		box.inflate(std::numeric_limits<float>::quiet_NaN());
		CHECK(box == RectangleF(2.0f, 3.0f, 10.0f, 20.0f));
	}

	TEST_CASE("RectangleF utility accessors and transforms")
	{
		RectangleF rect(2.0f, 4.0f, 10.0f, 6.0f);
		CHECK(rect.top_right() == Point2F(12.0f, 4.0f));
		CHECK(rect.bottom_left() == Point2F(2.0f, 10.0f));
		CHECK(rect.contains(RectangleF(3.0f, 5.0f, 4.0f, 2.0f)));
		CHECK_FALSE(rect.contains(RectangleF(15.0f, 6.0f, 2.0f, 2.0f)));

		const RectangleF joined = RectangleF::union_of(
			RectangleF(0.0f, 0.0f, 5.0f, 4.0f),
			RectangleF(3.0f, 2.0f, 7.0f, 8.0f));
		CHECK(joined == RectangleF(0.0f, 0.0f, 10.0f, 10.0f));

		rect.offset(Vector2F(3.0f, -1.0f));
		CHECK(rect == RectangleF(5.0f, 3.0f, 10.0f, 6.0f));
		rect.scale(2.0f, 2.0f);
		CHECK(rect.width == 20.0f);
		CHECK(rect.height == 12.0f);
		rect.scale(Vector2F(0.5f, 1.0f));
		CHECK(rect.width == 10.0f);
		CHECK(rect.height == 12.0f);
		rect.scale(2.0f, 1.0f);
		CHECK(rect.width == 20.0f);
		CHECK(rect.height == 12.0f);
		rect.inflate(1.0f);
		CHECK(rect.width == 22.0f);
		CHECK(rect.height == 14.0f);
		rect.set_position(Vector2F(1.0f, 2.0f));
		CHECK(rect.top_left() == Point2F(1.0f, 2.0f));
		rect.set_size(Vector2F(8.0f, 4.0f));
		CHECK(rect.size() == Vector2F(8.0f, 4.0f));
		rect.set_position_at_center(Vector2F(20.0f, 30.0f));
		CHECK(rect.center() == Vector2F(20.0f, 30.0f));

		const float nan = std::numeric_limits<float>::quiet_NaN();
		const Point2F bad_later[2] = { Point2F(0.0f, 0.0f), Point2F(nan, 5.0f) };
		CHECK(RectangleF::bounding_box_of(bad_later) == RectangleF(0.0f, 0.0f, 0.0f, 5.0f));
		const Point2F bad_first[2] = { Point2F(nan, 0.0f), Point2F(5.0f, 5.0f) };
		CHECK(std::isnan(RectangleF::bounding_box_of(bad_first).x));
	}
}
