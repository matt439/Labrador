#include <doctest/doctest.h>

#include "engine/collision/queries.h"
#include "engine/math/circle.h"
#include "engine/math/quad.h"
#include "engine/math/rectangle_rotated.h"
#include "engine/math/rectanglef.h"
#include "engine/math/shape.h"
#include "engine/math/shape_type.h"
#include "engine/math/triangle.h"
#include "engine/math/vector2f.h"
#include "tests/collision/stub_collider.h"

#include <cmath>
#include <limits>
#include <optional>
#include <stdexcept>
#include <vector>

using namespace labrador;

namespace
{
	class NoneShape final : public Shape
	{
	public:
		RectangleF bounding_box() const override { return RectangleF(0.0f, 0.0f, 10.0f, 10.0f); }
		ShapeType shape_type() const override { return ShapeType::none; }
		Vector2F center() const override { return Vector2F(5.0f, 5.0f); }
		void offset(const Vector2F&) override {}
		void inflate(float) override {}
	};

	class CircleCollider final : public StubCollider
	{
	public:
		CircleCollider(const Circle& circle, CollisionLayer layer) :
			StubCollider(circle.bounding_box(), layer, all_collision_layers, 0),
			circle_(circle)
		{
		}

		const Shape* shape() const override { return &this->circle_; }
		RectangleF bounds() const override { return this->circle_.bounding_box(); }

	private:
		Circle circle_;
	};
}

TEST_SUITE("CollisionQueriesTests")
{
	TEST_CASE("segment_cast_shape hits and misses RectangleF with outward normal")
	{
		const RectangleF rect(10.0f, 10.0f, 20.0f, 20.0f);

		// Horizontal ray hitting left edge.
		const std::optional<ShapeHit> hit =
			segment_cast_shape(Point2F(0.0f, 20.0f), Point2F(40.0f, 20.0f), rect);
		REQUIRE(hit.has_value());
		CHECK(hit->fraction == doctest::Approx(0.25f));
		CHECK(hit->point.x == doctest::Approx(10.0f));
		CHECK(hit->point.y == doctest::Approx(20.0f));
		CHECK(hit->normal.x == doctest::Approx(-1.0f));
		CHECK(hit->normal.y == doctest::Approx(0.0f));

		// Vertical ray hitting bottom edge.
		const std::optional<ShapeHit> vert =
			segment_cast_shape(Point2F(15.0f, 50.0f), Point2F(15.0f, 10.0f), rect);
		REQUIRE(vert.has_value());
		CHECK(vert->fraction == doctest::Approx(0.5f));
		CHECK(vert->point.x == doctest::Approx(15.0f));
		CHECK(vert->point.y == doctest::Approx(30.0f));
		CHECK(vert->normal.x == doctest::Approx(0.0f));
		CHECK(vert->normal.y == doctest::Approx(1.0f));

		// Misses above and stops short.
		CHECK_FALSE(segment_cast_shape(
			Point2F(0.0f, 5.0f), Point2F(40.0f, 5.0f), rect).has_value());
		CHECK_FALSE(segment_cast_shape(
			Point2F(0.0f, 20.0f), Point2F(9.0f, 20.0f), rect).has_value());

		// Start inside returns fraction 0, point = start, normal = zero.
		const std::optional<ShapeHit> inside =
			segment_cast_shape(Point2F(15.0f, 15.0f), Point2F(40.0f, 15.0f), rect);
		REQUIRE(inside.has_value());
		CHECK(inside->fraction == doctest::Approx(0.0f));
		CHECK(inside->point == Point2F(15.0f, 15.0f));
		CHECK(inside->normal == Vector2F::zero);

		// Zero-length segment outside misses, inside hits.
		CHECK_FALSE(segment_cast_shape(
			Point2F(0.0f, 0.0f), Point2F(0.0f, 0.0f), rect).has_value());
		CHECK(segment_cast_shape(
			Point2F(15.0f, 15.0f), Point2F(15.0f, 15.0f), rect).has_value());
	}

	TEST_CASE("segment_cast_shape handles Circle, Triangle, Quad, RectangleRotated and none")
	{
		// Circle.
		const Circle circle(Vector2F(20.0f, 0.0f), 5.0f);
		const std::optional<ShapeHit> circle_hit =
			segment_cast_shape(Point2F(0.0f, 0.0f), Point2F(30.0f, 0.0f), circle);
		REQUIRE(circle_hit.has_value());
		CHECK(circle_hit->fraction == doctest::Approx(0.5f));
		CHECK(circle_hit->point.x == doctest::Approx(15.0f));
		CHECK(circle_hit->point.y == doctest::Approx(0.0f));
		CHECK(circle_hit->normal.x == doctest::Approx(-1.0f));
		CHECK(circle_hit->normal.y == doctest::Approx(0.0f));

		const Circle invalid_circle(Vector2F(20.0f, 0.0f), -5.0f);
		CHECK_FALSE(segment_cast_shape(
			Point2F(0.0f, 0.0f), Point2F(30.0f, 0.0f), invalid_circle).has_value());

		// Triangle (both CCW and CW winding produce outward normal).
		const Triangle tri(Point2F(10.0f, 0.0f), Point2F(20.0f, 10.0f), Point2F(10.0f, 20.0f));
		const std::optional<ShapeHit> tri_hit =
			segment_cast_shape(Point2F(0.0f, 10.0f), Point2F(20.0f, 10.0f), tri);
		REQUIRE(tri_hit.has_value());
		CHECK(tri_hit->fraction == doctest::Approx(0.5f));
		CHECK(tri_hit->point.x == doctest::Approx(10.0f));
		CHECK(tri_hit->point.y == doctest::Approx(10.0f));
		CHECK(tri_hit->normal.x == doctest::Approx(-1.0f));
		CHECK(tri_hit->normal.y == doctest::Approx(0.0f));

		const Triangle tri_cw(Point2F(10.0f, 0.0f), Point2F(10.0f, 20.0f), Point2F(20.0f, 10.0f));
		const std::optional<ShapeHit> tri_cw_hit =
			segment_cast_shape(Point2F(0.0f, 10.0f), Point2F(20.0f, 10.0f), tri_cw);
		REQUIRE(tri_cw_hit.has_value());
		CHECK(tri_cw_hit->fraction == doctest::Approx(0.5f));
		CHECK(tri_cw_hit->point.x == doctest::Approx(10.0f));
		CHECK(tri_cw_hit->point.y == doctest::Approx(10.0f));
		CHECK(tri_cw_hit->normal.x == doctest::Approx(-1.0f));
		CHECK(tri_cw_hit->normal.y == doctest::Approx(0.0f));

		// Endpoint landing on triangle vertex still hits.
		const std::optional<ShapeHit> tri_vertex =
			segment_cast_shape(Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f), tri);
		REQUIRE(tri_vertex.has_value());
		CHECK(tri_vertex->fraction == doctest::Approx(1.0f));

		// Quad.
		const Quad quad(RectangleF(10.0f, 10.0f, 10.0f, 10.0f));
		const std::optional<ShapeHit> quad_hit =
			segment_cast_shape(Point2F(0.0f, 15.0f), Point2F(20.0f, 15.0f), quad);
		REQUIRE(quad_hit.has_value());
		CHECK(quad_hit->fraction == doctest::Approx(0.5f));
		CHECK(quad_hit->normal.x == doctest::Approx(-1.0f));
		CHECK(quad_hit->normal.y == doctest::Approx(0.0f));

		// RectangleRotated (45-degree diamond centred at (20, 0)).
		const float inv_sqrt2 = 0.70710678f;
		const RectangleRotated obb(Point2F(20.0f, 0.0f),
			Vector2F(inv_sqrt2, inv_sqrt2), Vector2F(-inv_sqrt2, inv_sqrt2),
			Vector2F(5.0f, 5.0f));
		const std::optional<ShapeHit> obb_hit =
			segment_cast_shape(Point2F(0.0f, 0.0f), Point2F(40.0f, 0.0f), obb);
		REQUIRE(obb_hit.has_value());
		CHECK(obb_hit->point.x == doctest::Approx(20.0f - 5.0f * std::sqrt(2.0f)).epsilon(0.01));
		CHECK(Vector2F::dot(obb_hit->normal, Vector2F(1.0f, 0.0f)) < 0.0f);

		// ShapeType::none misses.
		const NoneShape none_shape;
		CHECK_FALSE(segment_cast_shape(
			Point2F(0.0f, 5.0f), Point2F(20.0f, 5.0f), none_shape).has_value());

		// Start-inside, zero-length, tangent, away, short, CW/CCW, and non-finite checks.
		const Circle c2(10.0f, 10.0f, 5.0f);
		const std::optional<ShapeHit> circle_in = segment_cast_shape(
			Point2F(10.0f, 10.0f), Point2F(20.0f, 10.0f), c2);
		REQUIRE(circle_in.has_value());
		CHECK(circle_in->fraction == 0.0f);
		CHECK(circle_in->point == Point2F(10.0f, 10.0f));
		CHECK(circle_in->normal == Vector2F::zero);
		CHECK(segment_cast_shape(Point2F(0.0f, 5.0f), Point2F(20.0f, 5.0f), c2).has_value());
		CHECK_FALSE(segment_cast_shape(Point2F(18.0f, 10.0f), Point2F(30.0f, 10.0f), c2).has_value());
		CHECK_FALSE(segment_cast_shape(Point2F(0.0f, 10.0f), Point2F(3.0f, 10.0f), c2).has_value());
		const float nan = std::numeric_limits<float>::quiet_NaN();
		const float inf = std::numeric_limits<float>::infinity();
		CHECK_THROWS_AS(segment_cast_shape(Point2F(nan, 0.0f), Point2F(1.0f, 0.0f), c2),
			std::invalid_argument);
		CHECK_THROWS_AS(segment_cast_shape(Point2F(0.0f, 0.0f), Point2F(inf, 0.0f), c2),
			std::invalid_argument);

		const Quad cw_quad(Point2F(0.0f, 0.0f), Point2F(0.0f, 10.0f),
			Point2F(10.0f, 10.0f), Point2F(10.0f, 0.0f));
		CHECK(segment_cast_shape(Point2F(-5.0f, 5.0f), Point2F(15.0f, 5.0f), cw_quad).has_value());
		CHECK_FALSE(segment_cast_shape(Point2F(-5.0f, 20.0f), Point2F(15.0f, 20.0f), cw_quad).has_value());
		const std::optional<ShapeHit> quad_in = segment_cast_shape(
			Point2F(5.0f, 5.0f), Point2F(5.0f, 5.0f), cw_quad);
		REQUIRE(quad_in.has_value());
		CHECK(quad_in->fraction == 0.0f);
		CHECK(quad_in->point == Point2F(5.0f, 5.0f));
		CHECK(quad_in->normal == Vector2F::zero);

		const RectangleRotated obb2(Point2F(10.0f, 10.0f), Vector2F(1.0f, 0.0f),
			Vector2F(0.0f, 1.0f), Vector2F(4.0f, 4.0f));
		CHECK_FALSE(segment_cast_shape(Point2F(0.0f, 30.0f), Point2F(20.0f, 30.0f), obb2).has_value());
		const std::optional<ShapeHit> obb_in = segment_cast_shape(
			Point2F(10.0f, 10.0f), Point2F(10.0f, 10.0f), obb2);
		REQUIRE(obb_in.has_value());
		CHECK(obb_in->fraction == 0.0f);
		CHECK(obb_in->point == Point2F(10.0f, 10.0f));
		CHECK(obb_in->normal == Vector2F::zero);

		CHECK_FALSE(segment_cast_shape(Point2F(0.0f, 5.0f), Point2F(20.0f, 5.0f),
			Triangle(Point2F(0.0f, 0.0f), Point2F(5.0f, 0.0f), Point2F(10.0f, 0.0f))).has_value());
	}

	TEST_CASE("shape_intersects_rectangle covers every shape type and rejects non-finite region")
	{
		const RectangleF region(0.0f, 0.0f, 10.0f, 10.0f);
		CHECK(shape_intersects_rectangle(RectangleF(5.0f, 5.0f, 10.0f, 10.0f), region));
		CHECK_FALSE(shape_intersects_rectangle(RectangleF(20.0f, 20.0f, 5.0f, 5.0f), region));
		CHECK(shape_intersects_rectangle(Circle(12.0f, 5.0f, 3.0f), region));
		CHECK_FALSE(shape_intersects_rectangle(Circle(20.0f, 5.0f, 2.0f), region));
		CHECK(shape_intersects_rectangle(
			Triangle(Point2F(5.0f, 5.0f), Point2F(15.0f, 5.0f), Point2F(5.0f, 15.0f)), region));
		CHECK(shape_intersects_rectangle(Quad(RectangleF(8.0f, 8.0f, 4.0f, 4.0f)), region));
		CHECK(shape_intersects_rectangle(
			RectangleRotated(Point2F(5.0f, 5.0f), Vector2F(1.0f, 0.0f),
				Vector2F(0.0f, 1.0f), Vector2F(2.0f, 2.0f)), region));
		CHECK_FALSE(shape_intersects_rectangle(NoneShape(), region));

		const float nan = std::numeric_limits<float>::quiet_NaN();
		CHECK_THROWS_AS(shape_intersects_rectangle(region, RectangleF(nan, 0.0f, 1.0f, 1.0f)),
			std::invalid_argument);
	}

	TEST_CASE("segment_cast, raycast and query_region order hits, filter layers and skip retired objects")
	{
		constexpr CollisionLayer wall = 1u << 0;
		constexpr CollisionLayer enemy = 1u << 1;

		StubCollider far_wall(RectangleF(40.0f, 0.0f, 10.0f, 20.0f), wall, all_collision_layers, 1);
		StubCollider near_enemy(RectangleF(20.0f, 0.0f, 10.0f, 20.0f), enemy, all_collision_layers, 2);
		CircleCollider retired(Circle(10.0f, 10.0f, 5.0f), enemy);
		retired.set_for_deletion(true);

		const std::vector<CollisionObject*> objects = { &far_wall, &near_enemy, &retired };

		// All layers: hits near_enemy (skips closer retired object).
		const std::optional<RayHit> all_hit =
			segment_cast(objects, Point2F(0.0f, 10.0f), Point2F(100.0f, 10.0f));
		REQUIRE(all_hit.has_value());
		CHECK(all_hit->object == &near_enemy);
		CHECK(all_hit->point.x == doctest::Approx(20.0f));

		// Wall layer only: skips near_enemy, hits far_wall.
		const std::optional<RayHit> wall_hit =
			raycast(objects, Point2F(0.0f, 10.0f), Vector2F(5.0f, 0.0f), 100.0f, wall);
		REQUIRE(wall_hit.has_value());
		CHECK(wall_hit->object == &far_wall);
		CHECK(wall_hit->point.x == doctest::Approx(40.0f));

		// Region query reuses results capacity and skips retired objects.
		std::vector<CollisionObject*> results;
		results.reserve(8);
		const size_t initial_capacity = results.capacity();
		query_region(objects, RectangleF(0.0f, 0.0f, 60.0f, 20.0f), results);
		REQUIRE(results.size() == 2);
		CHECK(results[0] == &far_wall);
		CHECK(results[1] == &near_enemy);
		CHECK(results.capacity() == initial_capacity);

		query_region(objects, RectangleF(0.0f, 0.0f, 60.0f, 20.0f), results, wall);
		REQUIRE(results.size() == 1);
		CHECK(results[0] == &far_wall);
	}

	TEST_CASE("invalid query arguments throw std::invalid_argument")
	{
		const std::vector<CollisionObject*> empty;
		const float nan = std::numeric_limits<float>::quiet_NaN();
		const float inf = std::numeric_limits<float>::infinity();

		CHECK_THROWS_AS(segment_cast(empty, Point2F(nan, 0.0f), Point2F(1.0f, 0.0f)),
			std::invalid_argument);
		CHECK_THROWS_AS(raycast(empty, Point2F(0.0f, 0.0f), Vector2F::zero, 10.0f),
			std::invalid_argument);
		CHECK_THROWS_AS(raycast(empty, Point2F(0.0f, 0.0f), Vector2F(1.0f, 0.0f), -1.0f),
			std::invalid_argument);
		CHECK_THROWS_AS(raycast(empty, Point2F(0.0f, 0.0f), Vector2F(1.0f, 0.0f), inf),
			std::invalid_argument);

		std::vector<CollisionObject*> results;
		CHECK_THROWS_AS(query_region(empty, RectangleF(0.0f, 0.0f, nan, 1.0f), results),
			std::invalid_argument);
		CHECK_THROWS_AS(raycast(empty, Point2F(nan, 0.0f), Vector2F(1.0f, 0.0f), 10.0f),
			std::invalid_argument);
		CHECK_THROWS_AS(raycast(empty, Point2F(std::numeric_limits<float>::max(), 0.0f),
			Vector2F(1.0f, 0.0f), std::numeric_limits<float>::max()), std::invalid_argument);
		CHECK_THROWS_AS(segment_cast(empty, Point2F(0.0f, 0.0f), Point2F(inf, 0.0f)),
			std::invalid_argument);
		CHECK_THROWS_AS(query_region(empty, RectangleF(std::numeric_limits<float>::max(), 0.0f,
			std::numeric_limits<float>::max(), 1.0f), results), std::invalid_argument);

		// Tie-breaking by object order, nullptr skipping, and max_distance == 0.0f.
		StubCollider first_box(RectangleF(10.0f, 0.0f, 10.0f, 10.0f), 1u, all_collision_layers, 1);
		StubCollider second_box(RectangleF(10.0f, 0.0f, 10.0f, 10.0f), 1u, all_collision_layers, 2);
		const std::vector<CollisionObject*> with_null = { nullptr, &first_box, &second_box };
		const std::optional<RayHit> tie = segment_cast(with_null, Point2F(0.0f, 5.0f), Point2F(30.0f, 5.0f));
		REQUIRE(tie.has_value());
		CHECK(tie->object == &first_box);
		const std::optional<RayHit> zero_ray = raycast(with_null, Point2F(15.0f, 5.0f), Vector2F(1.0f, 0.0f), 0.0f);
		REQUIRE(zero_ray.has_value());
		CHECK(zero_ray->fraction == 0.0f);
		CHECK(zero_ray->point == Point2F(15.0f, 5.0f));
		CHECK(zero_ray->normal == Vector2F::zero);
		query_region(with_null, RectangleF(0.0f, 0.0f, 30.0f, 30.0f), results);
		CHECK(results.size() == 2);
	}

	TEST_CASE("segment_cast pre-filter preserves wide spans without float width rounding")
	{
		StubCollider target(RectangleF(1.0f, 10.0f, 10.0f, 20.0f), 1u, all_collision_layers, 0);
		const std::vector<CollisionObject*> objects = { &target };
		const std::optional<RayHit> hit =
			segment_cast(objects, Point2F(-1.0e8f, 20.0f), Point2F(3.0f, 20.0f));
		REQUIRE(hit.has_value());
		CHECK(hit->object == &target);
	}

	TEST_CASE("segment_cast_shape and shape_intersects_rectangle handle custom ShapeType::rectangle without downcast")
	{
		struct CustomBox final : public Shape
		{
			RectangleF box;
			explicit CustomBox(const RectangleF& bounds) : box(bounds) {}
			RectangleF bounding_box() const override { return box; }
			ShapeType shape_type() const override { return ShapeType::rectangle; }
			Point2F center() const override { return box.center(); }
			void offset(const Vector2F& amount) override { box.offset(amount); }
			void inflate(float amount) override { box.inflate(amount); }
		};

		const CustomBox box(RectangleF(10.0f, 0.0f, 10.0f, 10.0f));
		const std::optional<ShapeHit> hit =
			segment_cast_shape(Point2F(0.0f, 5.0f), Point2F(30.0f, 5.0f), box);
		REQUIRE(hit.has_value());
		CHECK(hit->point.x == doctest::Approx(10.0f));
		CHECK(shape_intersects_rectangle(box, RectangleF(15.0f, 2.0f, 4.0f, 4.0f)));
		CHECK_FALSE(shape_intersects_rectangle(box, RectangleF(25.0f, 2.0f, 4.0f, 4.0f)));
		CHECK_FALSE(shape_intersects_rectangle(box, RectangleF(15.0f, 2.0f, -4.0f, 4.0f)));
	}

	TEST_CASE("segment casts return finite hits or nullopt for extreme finite magnitudes")
	{
		const Circle circle(Point2F::zero, 10.0f);
		const std::optional<ShapeHit> well_conditioned = segment_cast_shape(
			Point2F(-1.0e6f, 0.0f), Point2F(1.0e6f, 0.0f), circle);
		REQUIRE(well_conditioned.has_value());
		CHECK(well_conditioned->fraction >= 0.0f);
		CHECK(well_conditioned->fraction <= 1.0f);
		CHECK(std::isfinite(well_conditioned->point.x));
		CHECK(std::isfinite(well_conditioned->point.y));
		CHECK(std::isfinite(well_conditioned->normal.x));
		CHECK(std::isfinite(well_conditioned->normal.y));

		const std::optional<ShapeHit> circle_hit = segment_cast_shape(
			Point2F(-1.0e20f, 0.0f), Point2F(1.0e20f, 0.0f), circle);
		if (circle_hit.has_value())
		{
			CHECK(circle_hit->fraction >= 0.0f);
			CHECK(circle_hit->fraction <= 1.0f);
			CHECK(std::isfinite(circle_hit->point.x));
			CHECK(std::isfinite(circle_hit->point.y));
			CHECK(std::isfinite(circle_hit->normal.x));
			CHECK(std::isfinite(circle_hit->normal.y));
		}

		const RectangleF rect(10.0f, 10.0f, 20.0f, 20.0f);
		const std::optional<ShapeHit> rect_hit = segment_cast_shape(
			Point2F(-1.0e38f, 20.0f), Point2F(1.0e38f, 20.0f), rect);
		if (rect_hit.has_value())
		{
			CHECK(rect_hit->fraction >= 0.0f);
			CHECK(rect_hit->fraction <= 1.0f);
			CHECK(std::isfinite(rect_hit->point.x));
			CHECK(std::isfinite(rect_hit->point.y));
			CHECK(std::isfinite(rect_hit->normal.x));
			CHECK(std::isfinite(rect_hit->normal.y));
		}

		const Triangle tri(Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f), Point2F(0.0f, 10.0f));
		const std::optional<ShapeHit> tri_hit = segment_cast_shape(
			Point2F(-1.0e25f, 2.0f), Point2F(1.0e25f, 2.0f), tri);
		if (tri_hit.has_value())
		{
			CHECK(tri_hit->fraction >= 0.0f);
			CHECK(tri_hit->fraction <= 1.0f);
			CHECK(std::isfinite(tri_hit->point.x));
			CHECK(std::isfinite(tri_hit->point.y));
			CHECK(std::isfinite(tri_hit->normal.x));
			CHECK(std::isfinite(tri_hit->normal.y));
		}
	}

	TEST_CASE("queries reject invalid shapes and preserve hits on large-radius circles")
	{
		// F018: infinite-vertex triangle must not report start_inside or region hit.
		const float inf = std::numeric_limits<float>::infinity();
		const Triangle inf_tri(Point2F(0.0f, 0.0f), Point2F(10.0f, 0.0f), Point2F(1.0f, inf));
		CHECK_FALSE(segment_cast_shape(
			Point2F(2.0f, 5.0f), Point2F(2.0f, 6.0f), inf_tri).has_value());
		CHECK_FALSE(shape_intersects_rectangle(inf_tri, RectangleF(0.0f, 0.0f, 10.0f, 10.0f)));

		// F018: inverted rectangles are rejected symmetrically and overflowed regions throw.
		CHECK_FALSE(shape_intersects_rectangle(
			RectangleF(10.0f, 10.0f, -5.0f, -5.0f), RectangleF(0.0f, 0.0f, 20.0f, 20.0f)));
		CHECK_THROWS_AS(shape_intersects_rectangle(
			RectangleF(0.0f, 0.0f, 10.0f, 10.0f), RectangleF(3.0e38f, 0.0f, 3.0e38f, 10.0f)),
			std::invalid_argument);

		// F019: valid large-radius circle whose bounding_box() overflows is still hit.
		const Circle huge_circle(Point2F(-2.0e38f, 0.0f), 2.0e38f);
		CircleCollider circle_obj(huge_circle, 1u);
		const std::vector<CollisionObject*> objects = { &circle_obj };
		const std::optional<RayHit> hit = segment_cast(
			objects, Point2F(1.0e30f, 0.0f), Point2F(-1.0e30f, 0.0f), 1u);
		CHECK(hit.has_value());
		std::vector<CollisionObject*> region_results;
		query_region(objects, RectangleF(-10.0f, -10.0f, 20.0f, 20.0f), region_results, 1u);
		CHECK(region_results.size() == 1u);
	}

	TEST_CASE("queries throw on live layer-matching null shapes and skip filtered ones")
	{
		class NullShapeCollider final : public StubCollider
		{
		public:
			explicit NullShapeCollider(CollisionLayer layer) :
				StubCollider(RectangleF(0.0f, 0.0f, 10.0f, 10.0f), layer, all_collision_layers, 0)
			{
			}

			const Shape* shape() const override { return nullptr; }
			RectangleF bounds() const override { return RectangleF(0.0f, 0.0f, 10.0f, 10.0f); }
		};

		NullShapeCollider live_obj(1u);
		const std::vector<CollisionObject*> objects = { &live_obj };
		std::vector<CollisionObject*> region_results;

		CHECK_THROWS_AS(
			segment_cast(objects, Point2F(0.0f, 5.0f), Point2F(20.0f, 5.0f), 1u),
			std::invalid_argument);
		CHECK_THROWS_AS(
			raycast(objects, Point2F(0.0f, 5.0f), Vector2F(1.0f, 0.0f), 20.0f, 1u),
			std::invalid_argument);
		CHECK_THROWS_AS(
			query_region(objects, RectangleF(0.0f, 0.0f, 20.0f, 20.0f), region_results, 1u),
			std::invalid_argument);

		// Masked-out object is skipped before inspecting shape().
		CHECK_FALSE(segment_cast(objects, Point2F(0.0f, 5.0f), Point2F(20.0f, 5.0f), 2u).has_value());
		CHECK_FALSE(raycast(objects, Point2F(0.0f, 5.0f), Vector2F(1.0f, 0.0f), 20.0f, 2u).has_value());
		query_region(objects, RectangleF(0.0f, 0.0f, 20.0f, 20.0f), region_results, 2u);
		CHECK(region_results.empty());

		// Negative-extent region returns early without inspecting shape().
		query_region(objects, RectangleF(0.0f, 0.0f, -1.0f, 10.0f), region_results, 1u);
		CHECK(region_results.empty());

		// Retired object is skipped before inspecting shape().
		live_obj.set_for_deletion(true);
		CHECK_FALSE(segment_cast(objects, Point2F(0.0f, 5.0f), Point2F(20.0f, 5.0f), 1u).has_value());
		CHECK_FALSE(raycast(objects, Point2F(0.0f, 5.0f), Vector2F(1.0f, 0.0f), 20.0f, 1u).has_value());
		query_region(objects, RectangleF(0.0f, 0.0f, 20.0f, 20.0f), region_results, 1u);
		CHECK(region_results.empty());
	}

	TEST_CASE("cast_circle avoids catastrophic cancellation on long rays and queries reject default invalid shapes")
	{
		// F003: long near-miss and true-hit rays against small circles.
		const Circle unit(Point2F(0.0f, 0.0f), 1.0f);
		CHECK_FALSE(segment_cast_shape(
			Point2F(-1.0e8f, 1.4f), Point2F(1.0e8f, 1.4f), unit).has_value());
		CHECK_FALSE(segment_cast_shape(
			Point2F(-1.0e20f, 1.0e10f), Point2F(1.0e20f, 1.0e10f),
			Circle(Point2F(0.0f, 0.0f), 10.0f)).has_value());
		const std::optional<ShapeHit> hit = segment_cast_shape(
			Point2F(-1.0e8f, 0.5f), Point2F(1.0e8f, 0.5f), unit);
		REQUIRE(hit.has_value());
		CHECK(hit->point.x == doctest::Approx(-std::sqrt(0.75f)).epsilon(1.0e-4f));
		CHECK(hit->point.y == doctest::Approx(0.5f).epsilon(1.0e-4f));
		CHECK(hit->normal.x == doctest::Approx(-std::sqrt(0.75f)).epsilon(1.0e-4f));
		CHECK(hit->normal.y == doctest::Approx(0.5f).epsilon(1.0e-4f));

		// F010: invalid default-constructed Quad, RectangleRotated, and Triangle do not match regions.
		const RectangleF origin_region(-5.0f, -5.0f, 10.0f, 10.0f);
		CHECK_FALSE(shape_intersects_rectangle(Quad(), origin_region));
		CHECK_FALSE(shape_intersects_rectangle(RectangleRotated(), origin_region));
		CHECK_FALSE(shape_intersects_rectangle(Triangle(), origin_region));
	}

	TEST_CASE("queries reject ShapeType::none on live layer-matching objects and CollisionObject::bounds defaults to shape box")
	{
		class MinimalCollider final : public CollisionObject
		{
		public:
			explicit MinimalCollider(const RectangleF& rect) : rect_(rect) {}
			void update(float) override {}
			void draw(DrawList&) const override {}
			const Shape* shape() const override { return &this->rect_; }
			CollisionLayer layer() const override { return 1u; }
			CollisionMask mask() const override { return all_collision_layers; }
			CollisionTag tag() const override { return 0; }
			void on_contact(CollisionObject&, const Vector2F&, float) override {}
			bool for_deletion() const override { return false; }

		private:
			RectangleF rect_;
		};

		const MinimalCollider box(RectangleF(12.0f, 34.0f, 56.0f, 78.0f));
		CHECK(box.bounds() == RectangleF(12.0f, 34.0f, 56.0f, 78.0f));

		class NoneShapeCollider final : public StubCollider
		{
		public:
			NoneShapeCollider() :
				StubCollider(RectangleF(0.0f, 0.0f, 10.0f, 10.0f), 1u, all_collision_layers, 0)
			{
			}
			const Shape* shape() const override { return &this->none_; }

		private:
			NoneShape none_;
		};

		NoneShapeCollider none_obj;
		const std::vector<CollisionObject*> objects = { &none_obj };
		std::vector<CollisionObject*> results;

		CHECK_THROWS_AS(
			segment_cast(objects, Point2F(0.0f, 5.0f), Point2F(20.0f, 5.0f), 1u),
			std::invalid_argument);
		CHECK_THROWS_AS(
			raycast(objects, Point2F(0.0f, 5.0f), Vector2F(1.0f, 0.0f), 20.0f, 1u),
			std::invalid_argument);
		CHECK_THROWS_AS(
			query_region(objects, RectangleF(0.0f, 0.0f, 20.0f, 20.0f), results, 1u),
			std::invalid_argument);
	}
}
