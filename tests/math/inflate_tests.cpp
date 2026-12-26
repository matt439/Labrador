#include <doctest/doctest.h>

#include "engine/math/intersects.h"
#include "engine/math/quad.h"
#include "engine/math/triangle.h"
#include "engine/math/vector2f.h"

#include <cmath>
#include <limits>
#include <stdexcept>
#include <tuple>

using namespace labrador;

TEST_SUITE("Inflate")
{
	TEST_CASE("inflate never leaves a vertex outside the shape it grew from")
	{
		// The "an inflated shape contains the shape it grew from" case
		// uses well-formed triangles. These are the two shapes where a
		// mitre solve without a guard breaks the contract outright.

		SUBCASE("a collinear triangle is left alone rather than mangled")
		{
			// No interior means no outward: the centroid is on the same
			// line as every vertex, so an orientation test scores exactly
			// zero for all three edges and flips no normal. Inflated
			// regardless, this one becomes {(0,1), (5,1), (10,-1)}, which
			// contains neither (0,0) nor (10,0).
			Triangle collinear(Point2F(0.0f, 0.0f), Point2F(5.0f, 0.0f),
				Point2F(10.0f, 0.0f));
			const Triangle before = collinear;

			collinear.inflate(1.0f);

			CHECK(collinear == before);
		}

		SUBCASE("a needle's tip is not pushed sideways off its own mitre")
		{
			// The determinant at the tip is -2e-5, inside default_epsilon, so the
			// parallel branch fired and moved the tip one unit UP. The
			// edges are not parallel: they double back, and they meet a
			// long way to the left.
			const Point2F tip(0.0f, 0.0f);
			Triangle needle(tip, Point2F(100.0f, 0.001f),
				Point2F(100.0f, -0.001f));

			needle.inflate(1.0f);

			CHECK(triangle_point_intersect(needle, tip));

			// Every original vertex, not just the awkward one.
			CHECK(triangle_point_intersect(needle, Point2F(100.0f, 0.001f)));
			CHECK(triangle_point_intersect(needle, Point2F(100.0f, -0.001f)));

			// The mitre goes outward, which is the direction that matters.
			CHECK(needle.point_0().x < tip.x);
		}

		SUBCASE("a straight-through vertex still takes the parallel push")
		{
			// Quad::is_valid() rejects strictly collinear edges, so bow the
			// midpoint outward by 1e-4 along the top edge. That keeps the
			// diagonals strictly crossing while putting |determinant| inside
			// default_epsilon with dot(n0, n1) > 0, hitting the parallel push.
			const Point2F top_mid(5.0f, -0.0001f);
			Quad quad(Point2F(0.0f, 0.0f), top_mid,
				Point2F(10.0f, 0.0f), Point2F(5.0f, 10.0f));

			quad.inflate(1.0f);

			CHECK(quad.point_1().x == doctest::Approx(5.0f).epsilon(0.001));
			CHECK(quad.point_1().y == doctest::Approx(-1.0f).epsilon(0.001));
			CHECK(quad_point_intersect(quad, Point2F(0.0f, 0.0f)));
			CHECK(quad_point_intersect(quad, top_mid));
			CHECK(quad_point_intersect(quad, Point2F(10.0f, 0.0f)));
			CHECK(quad_point_intersect(quad, Point2F(5.0f, 10.0f)));
		}
	}
	TEST_CASE("inflate moves every edge out by the full amount, not by a cosine")
	{
		// A radial inflate cannot hold this. Displacing a vertex by
		// `amount` along its ray from the centroid moves the edges meeting
		// there by only amount * cos(angle), so a sharp corner
		// under-inflates badly and a right angle by a factor of 1/sqrt(2).
		//
		// Measured from a FIXED interior point, captured before the
		// inflation. The centroid of the grown polygon is not the centroid
		// of the original, so measuring from the live centre would compare
		// against a reference that moved.
		const auto edge_distance = [](const Triangle& t, int i,
			const Point2F& from)
		{
			const Point2F a = t.points[i];
			const Point2F b = t.points[(i + 1) % 3];
			const Vector2F normal = Vector2F(-(b.y - a.y), b.x - a.x)
				.normalized();
			return std::abs(Vector2F::dot(from - a, normal));
		};

		// A deliberately sharp triangle, where a naive push is worst.
		Triangle t(Point2F(0.0f, 0.0f), Point2F(100.0f, 0.0f),
			Point2F(90.0f, 20.0f));

		const Point2F reference = t.center();

		float before[3];
		for (int i = 0; i < 3; i++)
		{
			before[i] = edge_distance(t, i, reference);
		}

		constexpr float amount = 5.0f;
		t.inflate(amount);

		for (int i = 0; i < 3; i++)
		{
			CAPTURE(i);
			CHECK(edge_distance(t, i, reference)
				== doctest::Approx(before[i] + amount).epsilon(0.001));
		}
	}
	TEST_CASE("an inflated shape contains the shape it grew from")
	{
		// The direction of the error is the contract. A collider that
		// grows by less than asked lets things visibly interpenetrate
		// while collision correctly reports no touch.
		const Triangle original(Point2F(10.0f, 10.0f), Point2F(60.0f, 12.0f),
			Point2F(20.0f, 40.0f));

		Triangle grown = original;
		grown.inflate(3.0f);

		for (int i = 0; i < 3; i++)
		{
			CAPTURE(i);
			CHECK(triangle_point_intersect(grown, original.points[i]));
		}

		// And a quad, which shares the implementation.
		const Quad square(Point2F(0.0f, 0.0f), Point2F(20.0f, 0.0f),
			Point2F(20.0f, 20.0f), Point2F(0.0f, 20.0f));
		Quad bigger = square;
		bigger.inflate(2.0f);

		// A square inflated by 2 is the square grown by 2 on every side.
		CHECK(bigger.point_0().x == doctest::Approx(-2.0f));
		CHECK(bigger.point_0().y == doctest::Approx(-2.0f));
		CHECK(bigger.point_2().x == doctest::Approx(22.0f));
		CHECK(bigger.point_2().y == doctest::Approx(22.0f));
	}
	TEST_CASE("inflate keeps ultra-thin slivers at world coordinates and ignores NaN vertices")
	{
		// F001: 2-ULP sliver at world coordinates (1000, 1000).
		const Point2F p0(1000.0f, 1000.0f);
		const Point2F p1(1010.0f, 1000.0f);
		const Point2F p2(1005.0f, 1000.0001220703125f);
		Triangle sliver(p0, p1, p2);
		sliver.inflate(1.0f);
		CHECK(triangle_point_intersect(sliver, p0));
		CHECK(triangle_point_intersect(sliver, p1));
		CHECK(triangle_point_intersect(sliver, p2));

		const float nan = std::numeric_limits<float>::quiet_NaN();
		Triangle poisoned(Point2F(nan, 0.0f), Point2F(10.0f, 0.0f), Point2F(0.0f, 10.0f));
		poisoned.inflate(1.0f);
		CHECK(std::isnan(poisoned.point_0().x));
		CHECK(poisoned.point_1() == Point2F(10.0f, 0.0f));
		CHECK(poisoned.point_2() == Point2F(0.0f, 10.0f));

		// Non-finite amount, overflow, coincident vertex, and CW/NaN Quad checks.
		Triangle ok(Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f), Point2F(0.0f, 10.0f));
		const Triangle ok_before = ok;
		ok.inflate(nan);
		CHECK(ok == ok_before);
		ok.inflate(std::numeric_limits<float>::infinity());
		CHECK(ok == ok_before);
		ok.inflate(std::numeric_limits<float>::max());
		CHECK(ok == ok_before);

		Triangle dup(Point2F(0.0f, 0.0f), Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f));
		const Triangle dup_before = dup;
		dup.inflate(1.0f);
		CHECK(dup == dup_before);

		Quad cw(Point2F(0.0f, 0.0f), Point2F(0.0f, 10.0f),
			Point2F(10.0f, 10.0f), Point2F(10.0f, 0.0f));
		const Quad cw_orig = cw;
		cw.inflate(2.0f);
		for (int i = 0; i < 4; ++i)
		{
			CHECK(quad_point_intersect(cw, cw_orig.points()[i]));
		}
		CHECK_THROWS_AS(std::ignore = Quad(Point2F(nan, 0.0f), Point2F(10.0f, 0.0f),
			Point2F(10.0f, 10.0f), Point2F(0.0f, 10.0f)), std::invalid_argument);
	}
}
