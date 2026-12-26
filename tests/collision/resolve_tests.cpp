#include <doctest/doctest.h>

#include "engine/collision/resolve.h"
#include "engine/math/vector2f.h"

#include <cmath>
#include <limits>
#include <stdexcept>

using labrador::separation;
using labrador::separation_along;
using labrador::slide;
using labrador::Vector2F;

TEST_CASE("separation moves against the normal, by the penetration")
{
	const Vector2F move = separation(Vector2F::direction_down, 12.0f);

	CHECK(move.x == doctest::Approx(0.0f));
	CHECK(move.y == doctest::Approx(-12.0f));
}

TEST_CASE("separation along an axis closes the overlap, not the distance")
{
	// A 3-4-5 slope, four units deep. Straight up the y axis, that is five
	// units of travel, not four - and getting this wrong is the difference
	// between standing on a ramp and sinking through it a little every frame.
	const Vector2F normal = Vector2F(3.0f, 4.0f).normalized();

	const Vector2F move =
		separation_along(normal, 4.0f, Vector2F::direction_down);

	CHECK(move.x == doctest::Approx(0.0f));
	CHECK(move.y == doctest::Approx(-5.0f));
}

TEST_CASE("separation along the normal itself is just separation")
{
	const Vector2F normal = Vector2F(1.0f, 2.0f).normalized();

	const Vector2F along = separation_along(normal, 7.0f, normal);
	const Vector2F direct = separation(normal, 7.0f);

	CHECK(along.x == doctest::Approx(direct.x));
	CHECK(along.y == doctest::Approx(direct.y));
}

TEST_CASE("an axis that cannot separate the pair is refused, not answered")
{
	// Perpendicular: no distance along this axis closes any of the overlap.
	// Zero would read as a translation and is not one.
	CHECK_THROWS_AS(separation_along(Vector2F::direction_right, 10.0f,
		Vector2F::direction_down), std::invalid_argument);

	// And the case that makes refusing near-perpendicular axes necessary rather than merely
	// tidy: a guard that only rejected a dot product below 1e-4 would let a
	// dot of 1.0001e-4 return a translation ten thousand times the
	// penetration - a silent teleport out of the primitive whose whole job is
	// safe arithmetic.
	const float tiny = 1.0001e-4f;
	const Vector2F almost_perpendicular =
		Vector2F(tiny, std::sqrt(1.0f - tiny * tiny));

	CHECK_THROWS_AS(separation_along(Vector2F::direction_right, 1.0f,
		almost_perpendicular), std::invalid_argument);

	// The bound is on the answer as much as on the input: anything accepted
	// travels at most ten times the overlap it closes.
	const Vector2F oblique = Vector2F(0.2f, std::sqrt(1.0f - 0.04f));
	const Vector2F move = separation_along(Vector2F::direction_right, 1.0f,
		oblique);
	CHECK(move.length() <= 10.0f);
}

TEST_CASE("separation_along checks the preconditions its header states")
{
	// The header says `normal` and `axis` must be unit length, and a longer
	// one of either throws.
	CHECK_THROWS_AS(separation_along(Vector2F::direction_down, 5.0f,
		Vector2F(0.0f, 3.0f)), std::invalid_argument);
	CHECK_THROWS_AS(separation_along(Vector2F(0.0f, 3.0f), 5.0f,
		Vector2F::direction_down), std::invalid_argument);

	// A manifold promises a positive penetration; zero and NaN are both
	// broken contracts rather than quiet no-ops.
	CHECK_THROWS_AS(separation_along(Vector2F::direction_down, 0.0f,
		Vector2F::direction_down), std::invalid_argument);
	CHECK_THROWS_AS(separation_along(Vector2F::direction_down,
		std::numeric_limits<float>::quiet_NaN(), Vector2F::direction_down),
		std::invalid_argument);
}

TEST_CASE("a floor takes the fall and leaves the run alone")
{
	// The whole point of the decomposition: one component dies, the other is
	// not touched. Zeroing the y axis happens to be right here, which is
	// exactly why it survived so long - flat ground is the case where the
	// wrong rule and the right one agree.
	const Vector2F run_and_fall = Vector2F(200.0f, 100.0f);

	const Vector2F after = slide(run_and_fall, Vector2F::direction_down);

	CHECK(after.x == doctest::Approx(200.0f));
	CHECK(after.y == doctest::Approx(0.0f));
}

TEST_CASE("a slope turns a fall into a slide, not a dead stop")
{
	// Landing on a 3-4-5 ramp at 100 straight down. Deleting the vertical
	// component leaves nothing at all; removing only the component into the
	// slope leaves 60 along it, which is what a player expects to feel.
	const Vector2F normal = Vector2F(3.0f, 4.0f).normalized();

	const Vector2F after = slide(Vector2F(0.0f, 100.0f), normal);

	CHECK(after.x == doctest::Approx(-48.0f));
	CHECK(after.y == doctest::Approx(36.0f));
	CHECK(after.length() == doctest::Approx(60.0f));
}

TEST_CASE("a run into a slope becomes a climb along it")
{
	// Running at 100 along the flat into the same ramp. The result still has
	// speed 80 and it now points up the hill. Zeroing the vertical velocity
	// on contact would delete that climb, since there is no vertical
	// component yet for it to find.
	const Vector2F normal = Vector2F(3.0f, 4.0f).normalized();

	const Vector2F after = slide(Vector2F(100.0f, 0.0f), normal);

	CHECK(after.x == doctest::Approx(64.0f));
	CHECK(after.y == doctest::Approx(-48.0f));
	CHECK(after.length() == doctest::Approx(80.0f));
}

TEST_CASE("a velocity already leaving the surface is untouched")
{
	// The frame a jump starts, the player is still in contact with the floor.
	// A resolver that clamps regardless would eat the jump.
	const Vector2F jump = Vector2F(0.0f, -300.0f);

	const Vector2F after = slide(jump, Vector2F::direction_down);

	CHECK(after == jump);
}

TEST_CASE("a velocity straight into the surface is stopped completely")
{
	const Vector2F after = slide(Vector2F(0.0f, 50.0f), Vector2F::direction_down);

	CHECK(after.x == doctest::Approx(0.0f));
	CHECK(after.y == doctest::Approx(0.0f));
}

TEST_CASE("a velocity already along the surface keeps all of it")
{
	const Vector2F along = Vector2F(150.0f, 0.0f);

	const Vector2F after = slide(along, Vector2F::direction_down);

	CHECK(after == along);
}

TEST_CASE("separation_along rejects every nonfinite unit-vector component")
{
	for (const float poison : { std::numeric_limits<float>::quiet_NaN(),
		std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity() })
	{
		for (const Vector2F invalid : { Vector2F(poison, 1.0f), Vector2F(1.0f, poison) })
		{
			CHECK_THROWS_AS(separation_along(invalid, 1.0f, Vector2F(0.0f, 1.0f)),
				std::invalid_argument);
			CHECK_THROWS_AS(separation_along(Vector2F(0.0f, 1.0f), 1.0f, invalid),
				std::invalid_argument);
		}
		CHECK_THROWS_AS(separation_along(Vector2F(0.0f, 1.0f), poison,
			Vector2F(0.0f, 1.0f)), std::invalid_argument);
	}
}

TEST_CASE("separation_along handles overflow and slide validates inputs")
{
	CHECK_THROWS_AS(separation_along(Vector2F::direction_right, 2.0e38f,
		Vector2F(0.5f, 0.8660254f)), std::invalid_argument);
	CHECK_THROWS_AS(slide(Vector2F(std::numeric_limits<float>::quiet_NaN(), 0.0f),
		Vector2F::direction_down), std::invalid_argument);
	CHECK_THROWS_AS(slide(Vector2F(1.0f, 2.0f), Vector2F(0.0f, 2.0f)),
		std::invalid_argument);
	CHECK_THROWS_AS(slide(Vector2F(1.0f, 2.0f), Vector2F::zero),
		std::invalid_argument);
	// Opposite-facing unit axis separates along -axis; perpendicular and negative penetration throw.
	CHECK(separation_along(Vector2F(0.0f, 1.0f), 1.0f,
		Vector2F(0.0f, -1.0f)) == Vector2F(0.0f, -1.0f));
	CHECK_THROWS_AS(separation_along(Vector2F(1.0f, 0.0f), 1.0f,
		Vector2F(0.0f, 1.0f)), std::invalid_argument);
	CHECK_THROWS_AS(separation_along(Vector2F(0.0f, 1.0f), -2.0f,
		Vector2F(0.0f, 1.0f)), std::invalid_argument);
}
