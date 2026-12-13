#include "engine/collision/queries.h"

#include "engine/math/circle.h"
#include "engine/math/ericson_math.h"
#include "engine/math/intersects.h"
#include "engine/math/quad.h"
#include "engine/math/rectangle_rotated.h"
#include "engine/math/rectanglef.h"
#include "engine/math/shape_type.h"
#include "engine/math/triangle.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace labrador
{
	namespace
	{
		bool is_finite_point(const Vector2F& v)
		{
			return std::isfinite(v.x) && std::isfinite(v.y);
		}

		bool is_finite_rect(const RectangleF& r)
		{
			return std::isfinite(r.x) && std::isfinite(r.y) &&
				std::isfinite(r.width) && std::isfinite(r.height);
		}

		std::optional<ShapeHit> cast_rectangle(const Point2F& start,
			const Point2F& end, const RectangleF& rect)
		{
			if (!is_finite_rect(rect) || rect.width < 0.0f || rect.height < 0.0f)
			{
				return std::nullopt;
			}

			const float min_x = rect.left();
			const float max_x = rect.right();
			const float min_y = rect.top();
			const float max_y = rect.bottom();

			if (start.x >= min_x && start.x <= max_x &&
				start.y >= min_y && start.y <= max_y)
			{
				return ShapeHit{ start, Vector2F::zero, 0.0f };
			}

			const Vector2F d = end - start;
			float t_min = 0.0f;
			float t_max = 1.0f;
			Vector2F hit_normal = Vector2F::zero;

			const auto test_axis = [&](float p, float dp, float slab_min,
				float slab_max, const Vector2F& neg_normal,
				const Vector2F& pos_normal) -> bool
			{
				if (dp == 0.0f)
				{
					return p >= slab_min && p <= slab_max;
				}
				float t1 = (slab_min - p) / dp;
				float t2 = (slab_max - p) / dp;
				Vector2F n = neg_normal;
				if (t1 > t2)
				{
					std::swap(t1, t2);
					n = pos_normal;
				}
				if (t1 > t_min)
				{
					t_min = t1;
					hit_normal = n;
				}
				if (t2 < t_max)
				{
					t_max = t2;
				}
				return t_min <= t_max;
			};

			if (!test_axis(start.x, d.x, min_x, max_x,
				Vector2F(-1.0f, 0.0f), Vector2F(1.0f, 0.0f)))
			{
				return std::nullopt;
			}
			if (!test_axis(start.y, d.y, min_y, max_y,
				Vector2F(0.0f, -1.0f), Vector2F(0.0f, 1.0f)))
			{
				return std::nullopt;
			}

			return ShapeHit{ start + d * t_min, hit_normal, t_min };
		}

		std::optional<ShapeHit> cast_circle(const Point2F& start,
			const Point2F& end, const Circle& circle)
		{
			if (!circle.is_valid())
			{
				return std::nullopt;
			}

			const Vector2F m = start - circle.center();
			const float r = circle.radius();
			const float c = Vector2F::dot(m, m) - r * r;
			if (c <= 0.0f)
			{
				return ShapeHit{ start, Vector2F::zero, 0.0f };
			}

			const Vector2F d = end - start;
			const float a = Vector2F::dot(d, d);
			if (a == 0.0f)
			{
				return std::nullopt;
			}

			const float b = Vector2F::dot(m, d);
			if (b > 0.0f)
			{
				return std::nullopt;
			}

			const float discr = b * b - a * c;
			if (discr < 0.0f)
			{
				return std::nullopt;
			}

			const float t = (-b - std::sqrt(discr)) / a;
			if (t < 0.0f || t > 1.0f)
			{
				return std::nullopt;
			}

			const Point2F hit_point = start + d * t;
			const Vector2F normal = (hit_point - circle.center()).normalized();
			return ShapeHit{ hit_point, normal, t };
		}

		// Cyrus-Beck half-plane clipping against a convex polygon. Closed on
		// boundaries so vertex hits and endpoints landing on an edge register
		// consistently with test_segment_convex_polygon.
		std::optional<ShapeHit> cast_polygon(const Point2F& start,
			const Point2F& end, std::span<const Point2F> vertices,
			bool start_inside)
		{
			const float area = signed_area(vertices);
			if (!(area > 0.0f || area < 0.0f))
			{
				return std::nullopt;
			}

			if (start_inside)
			{
				return ShapeHit{ start, Vector2F::zero, 0.0f };
			}

			const float orientation = area > 0.0f ? 1.0f : -1.0f;
			float t_first = 0.0f;
			float t_last = 1.0f;
			Vector2F hit_normal = Vector2F::zero;
			bool entered = false;

			for (size_t i = 0; i < vertices.size(); ++i)
			{
				const Point2F& from = vertices[i];
				const Point2F& to = vertices[(i + 1) % vertices.size()];
				const Vector2F edge = to - from;

				const float side_a =
					Vector2F::cross(edge, start - from) * orientation;
				const float side_b =
					Vector2F::cross(edge, end - from) * orientation;

				if (std::isnan(side_a) || std::isnan(side_b))
				{
					return std::nullopt;
				}
				if (side_a < 0.0f && side_b < 0.0f)
				{
					return std::nullopt;
				}
				if (side_a >= 0.0f && side_b >= 0.0f)
				{
					continue;
				}

				const float t = side_a / (side_a - side_b);
				if (side_a < 0.0f)
				{
					if (!entered || t > t_first)
					{
						t_first = t;
						entered = true;
						hit_normal = Vector2F(
							edge.y * orientation, -edge.x * orientation).normalized();
					}
				}
				else if (t < t_last)
				{
					t_last = t;
				}

				if (t_first > t_last)
				{
					return std::nullopt;
				}
			}

			return ShapeHit{ start + (end - start) * t_first, hit_normal, t_first };
		}
	}

	std::optional<ShapeHit> segment_cast_shape(const Point2F& start,
		const Point2F& end, const Shape& shape)
	{
		if (!is_finite_point(start) || !is_finite_point(end))
		{
			throw std::invalid_argument(
				"segment_cast_shape requires finite start and end points.");
		}

		switch (shape.shape_type())
		{
		case ShapeType::rectangle:
			return cast_rectangle(start, end,
				static_cast<const RectangleF&>(shape));
		case ShapeType::circle:
			return cast_circle(start, end,
				static_cast<const Circle&>(shape));
		case ShapeType::triangle:
		{
			const Triangle& tri = static_cast<const Triangle&>(shape);
			const std::array<Point2F, 3> verts = {
				tri.point_0(), tri.point_1(), tri.point_2() };
			return cast_polygon(start, end, verts,
				triangle_point_intersect(tri, start));
		}
		case ShapeType::quad:
		{
			const Quad& q = static_cast<const Quad&>(shape);
			const std::array<Point2F, 4> verts = {
				q.point_0(), q.point_1(), q.point_2(), q.point_3() };
			return cast_polygon(start, end, verts,
				quad_point_intersect(q, start));
		}
		case ShapeType::rectangle_rotated:
		{
			const RectangleRotated& rr =
				static_cast<const RectangleRotated&>(shape);
			const std::array<Point2F, 4> verts = rr.points();
			return cast_polygon(start, end, verts,
				point_rectangle_rotated_intersect(start, rr));
		}
		case ShapeType::none:
			return std::nullopt;
		}
		return std::nullopt;
	}

	bool shape_intersects_rectangle(const Shape& shape,
		const RectangleF& region)
	{
		if (!is_finite_rect(region))
		{
			throw std::invalid_argument(
				"shape_intersects_rectangle requires a finite region.");
		}

		switch (shape.shape_type())
		{
		case ShapeType::rectangle:
			return region.intersects(static_cast<const RectangleF&>(shape));
		case ShapeType::circle:
			return rectangle_circle_intersect(region,
				static_cast<const Circle&>(shape));
		case ShapeType::triangle:
			return rectangle_triangle_intersect(region,
				static_cast<const Triangle&>(shape));
		case ShapeType::quad:
			return rectangle_quad_intersect(region,
				static_cast<const Quad&>(shape));
		case ShapeType::rectangle_rotated:
			return rectangle_rotated_rectangle_intersect(region,
				static_cast<const RectangleRotated&>(shape));
		case ShapeType::none:
			return false;
		}
		return false;
	}

	std::optional<RayHit> segment_cast(
		std::span<CollisionObject* const> objects,
		const Point2F& start,
		const Point2F& end,
		CollisionMask layer_mask)
	{
		if (!is_finite_point(start) || !is_finite_point(end))
		{
			throw std::invalid_argument(
				"segment_cast requires finite start and end points.");
		}

		const float min_x = std::min(start.x, end.x);
		const float min_y = std::min(start.y, end.y);
		const float max_x = std::max(start.x, end.x);
		const float max_y = std::max(start.y, end.y);
		const RectangleF seg_box(min_x, min_y, max_x - min_x, max_y - min_y);

		std::optional<RayHit> best;
		for (CollisionObject* const object : objects)
		{
			if (object == nullptr || object->for_deletion())
			{
				continue;
			}
			if ((object->layer() & layer_mask) == 0u)
			{
				continue;
			}
			const Shape* shape = object->shape();
			if (shape == nullptr)
			{
				continue;
			}
			if (!seg_box.intersects(shape->bounding_box()))
			{
				continue;
			}

			const std::optional<ShapeHit> hit =
				segment_cast_shape(start, end, *shape);
			if (hit.has_value() &&
				(!best.has_value() || hit->fraction < best->fraction))
			{
				best = RayHit{ object, hit->point, hit->normal, hit->fraction };
			}
		}
		return best;
	}

	std::optional<RayHit> raycast(
		std::span<CollisionObject* const> objects,
		const Point2F& origin,
		const Vector2F& direction,
		float max_distance,
		CollisionMask layer_mask)
	{
		if (!is_finite_point(origin) || !is_finite_point(direction) ||
			!std::isfinite(max_distance) || max_distance < 0.0f)
		{
			throw std::invalid_argument(
				"raycast requires finite origin/direction and non-negative max_distance.");
		}
		const float length = direction.length();
		if (length <= 0.0f || !std::isfinite(length))
		{
			throw std::invalid_argument(
				"raycast requires a non-zero finite direction.");
		}
		const Vector2F unit_dir = direction / length;
		const Point2F end = origin + unit_dir * max_distance;
		if (!is_finite_point(end))
		{
			throw std::invalid_argument(
				"raycast end point overflowed finite float range.");
		}
		return segment_cast(objects, origin, end, layer_mask);
	}

	void query_region(
		std::span<CollisionObject* const> objects,
		const RectangleF& region,
		std::vector<CollisionObject*>& results,
		CollisionMask layer_mask)
	{
		results.clear();
		if (!is_finite_rect(region))
		{
			throw std::invalid_argument(
				"query_region requires a finite region.");
		}

		for (CollisionObject* const object : objects)
		{
			if (object == nullptr || object->for_deletion())
			{
				continue;
			}
			if ((object->layer() & layer_mask) == 0u)
			{
				continue;
			}
			const Shape* shape = object->shape();
			if (shape == nullptr)
			{
				continue;
			}
			if (!region.intersects(shape->bounding_box()))
			{
				continue;
			}
			if (shape_intersects_rectangle(*shape, region))
			{
				results.push_back(object);
			}
		}
	}
}
