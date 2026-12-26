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
#include <utility>

namespace labrador
{
	namespace
	{
		bool is_finite_point(const Vector2F& point)
		{
			return std::isfinite(point.x) && std::isfinite(point.y);
		}

		bool is_finite_rectangle(const RectangleF& rectangle)
		{
			return std::isfinite(rectangle.x) && std::isfinite(rectangle.y) &&
				std::isfinite(rectangle.width) && std::isfinite(rectangle.height) &&
				std::isfinite(rectangle.right()) && std::isfinite(rectangle.bottom());
		}

		bool all_finite(std::span<const Point2F> vertices)
		{
			for (const Point2F& vertex : vertices)
			{
				if (!is_finite_point(vertex))
				{
					return false;
				}
			}
			return true;
		}

		bool has_nonzero_area(std::span<const Point2F> vertices)
		{
			if (vertices.size() < 3 || !all_finite(vertices))
			{
				return false;
			}
			const Point2F& origin = vertices[0];
			double twice_area = 0.0;
			for (size_t i = 1; i + 1 < vertices.size(); ++i)
			{
				twice_area += (static_cast<double>(vertices[i].x) - origin.x) *
					(static_cast<double>(vertices[i + 1].y) - origin.y) -
					(static_cast<double>(vertices[i].y) - origin.y) *
					(static_cast<double>(vertices[i + 1].x) - origin.x);
			}
			return std::isfinite(twice_area) && twice_area != 0.0;
		}

		std::optional<ShapeHit> cast_rectangle(const Point2F& start,
			const Point2F& end, const RectangleF& rectangle)
		{
			if (!is_finite_rectangle(rectangle) || rectangle.width < 0.0f || rectangle.height < 0.0f)
			{
				return std::nullopt;
			}

			const double min_x = static_cast<double>(rectangle.x);
			const double max_x = min_x + static_cast<double>(rectangle.width);
			const double min_y = static_cast<double>(rectangle.y);
			const double max_y = min_y + static_cast<double>(rectangle.height);
			const double start_x = static_cast<double>(start.x);
			const double start_y = static_cast<double>(start.y);

			if (start_x >= min_x && start_x <= max_x &&
				start_y >= min_y && start_y <= max_y)
			{
				return ShapeHit{ start, Vector2F::zero, 0.0f };
			}

			const double delta_x = static_cast<double>(end.x) - start_x;
			const double delta_y = static_cast<double>(end.y) - start_y;
			double t_min = 0.0;
			double t_max = 1.0;
			Vector2F hit_normal = Vector2F::zero;

			const auto test_axis = [&](double position, double delta, double slab_min,
				double slab_max, const Vector2F& negative_normal,
				const Vector2F& positive_normal) -> bool
			{
				if (delta == 0.0)
				{
					return position >= slab_min && position <= slab_max;
				}
				double t1 = (slab_min - position) / delta;
				double t2 = (slab_max - position) / delta;
				Vector2F normal = negative_normal;
				if (t1 > t2)
				{
					std::swap(t1, t2);
					normal = positive_normal;
				}
				if (t1 > t_min)
				{
					t_min = t1;
					hit_normal = normal;
				}
				if (t2 < t_max)
				{
					t_max = t2;
				}
				return std::isfinite(t_min) && std::isfinite(t_max) &&
					t_min <= t_max;
			};

			if (!test_axis(start_x, delta_x, min_x, max_x,
				Vector2F(-1.0f, 0.0f), Vector2F(1.0f, 0.0f)))
			{
				return std::nullopt;
			}
			if (!test_axis(start_y, delta_y, min_y, max_y,
				Vector2F(0.0f, -1.0f), Vector2F(0.0f, 1.0f)))
			{
				return std::nullopt;
			}

			if (!(t_min >= 0.0 && t_min <= 1.0) || !std::isfinite(t_min))
			{
				return std::nullopt;
			}

			const Point2F hit_point(
				static_cast<float>(start_x + delta_x * t_min),
				static_cast<float>(start_y + delta_y * t_min));
			const float fraction = static_cast<float>(t_min);
			if (!is_finite_point(hit_point) || !std::isfinite(fraction))
			{
				return std::nullopt;
			}
			return ShapeHit{ hit_point, hit_normal, fraction };
		}

		std::optional<ShapeHit> cast_circle(const Point2F& start,
			const Point2F& end, const Circle& circle)
		{
			if (!circle.is_valid())
			{
				return std::nullopt;
			}

			const double center_x = static_cast<double>(circle.center().x);
			const double center_y = static_cast<double>(circle.center().y);
			const double offset_x = static_cast<double>(start.x) - center_x;
			const double offset_y = static_cast<double>(start.y) - center_y;
			const double radius = static_cast<double>(circle.radius());
			const double start_distance_sq = offset_x * offset_x + offset_y * offset_y;
			const double radius_sq = radius * radius;
			if (!std::isfinite(start_distance_sq) || !std::isfinite(radius_sq))
			{
				return std::nullopt;
			}
			if (start_distance_sq <= radius_sq)
			{
				return ShapeHit{ start, Vector2F::zero, 0.0f };
			}

			const double delta_x =
				static_cast<double>(end.x) - static_cast<double>(start.x);
			const double delta_y =
				static_cast<double>(end.y) - static_cast<double>(start.y);
			const double a = delta_x * delta_x + delta_y * delta_y;
			if (!(a > 0.0) || !std::isfinite(a))
			{
				return std::nullopt;
			}

			const double b = offset_x * delta_x + offset_y * delta_y;
			if (!std::isfinite(b) || b > 0.0)
			{
				return std::nullopt;
			}

			// Project the circle center onto the infinite line first to avoid
			// catastrophic cancellation in b*b - a*c when |start - center| >> radius.
			const double t_closest = -b / a;
			if (!std::isfinite(t_closest))
			{
				return std::nullopt;
			}
			const double closest_offset_x = offset_x + t_closest * delta_x;
			const double closest_offset_y = offset_y + t_closest * delta_y;
			const double closest_distance_sq = closest_offset_x * closest_offset_x +
				closest_offset_y * closest_offset_y;
			const double half_chord_sq = radius_sq - closest_distance_sq;
			if (!(half_chord_sq >= 0.0) || !std::isfinite(half_chord_sq))
			{
				return std::nullopt;
			}

			const double half_chord_t = std::sqrt(half_chord_sq / a);
			const double t = t_closest - half_chord_t;
			if (!(t >= 0.0 && t <= 1.0) || !std::isfinite(t))
			{
				return std::nullopt;
			}

			// Compute the hit offset directly relative to circle center so long
			// rays retain full normal and hit-point precision.
			const double normal_x = closest_offset_x - delta_x * half_chord_t;
			const double normal_y = closest_offset_y - delta_y * half_chord_t;
			const double hit_x = center_x + normal_x;
			const double hit_y = center_y + normal_y;
			const Point2F hit_point(
				static_cast<float>(hit_x), static_cast<float>(hit_y));
			const float fraction = static_cast<float>(t);
			const double normal_length = std::hypot(normal_x, normal_y);
			const Vector2F normal = (normal_length > 0.0 && std::isfinite(normal_length))
				? Vector2F(static_cast<float>(normal_x / normal_length),
					static_cast<float>(normal_y / normal_length))
				: Vector2F::zero;
			if (!is_finite_point(hit_point) || !is_finite_point(normal) ||
				!std::isfinite(fraction))
			{
				return std::nullopt;
			}
			return ShapeHit{ hit_point, normal, fraction };
		}

		// Cyrus-Beck half-plane clipping against a convex polygon. Closed on
		// boundaries so vertex hits and endpoints landing on an edge register
		// consistently with test_segment_convex_polygon.
		std::optional<ShapeHit> cast_polygon(const Point2F& start,
			const Point2F& end, std::span<const Point2F> vertices,
			bool start_inside)
		{
			if (vertices.size() < 3 || !all_finite(vertices))
			{
				return std::nullopt;
			}
			const Point2F& origin = vertices[0];
			double twice_area = 0.0;
			for (size_t i = 1; i + 1 < vertices.size(); ++i)
			{
				twice_area += (static_cast<double>(vertices[i].x) - origin.x) *
					(static_cast<double>(vertices[i + 1].y) - origin.y) -
					(static_cast<double>(vertices[i].y) - origin.y) *
					(static_cast<double>(vertices[i + 1].x) - origin.x);
			}
			if (!std::isfinite(twice_area) || twice_area == 0.0)
			{
				return std::nullopt;
			}

			if (start_inside)
			{
				return ShapeHit{ start, Vector2F::zero, 0.0f };
			}

			const double orientation = twice_area > 0.0 ? 1.0 : -1.0;
			double t_first = 0.0;
			double t_last = 1.0;
			Vector2F hit_normal = Vector2F::zero;
			bool entered = false;
			const double start_x = static_cast<double>(start.x);
			const double start_y = static_cast<double>(start.y);
			const double end_x = static_cast<double>(end.x);
			const double end_y = static_cast<double>(end.y);

			for (size_t i = 0; i < vertices.size(); ++i)
			{
				const Point2F& from = vertices[i];
				const Point2F& to = vertices[(i + 1) % vertices.size()];
				const double edge_x =
					static_cast<double>(to.x) - static_cast<double>(from.x);
				const double edge_y =
					static_cast<double>(to.y) - static_cast<double>(from.y);

				const double side_a = (edge_x * (start_y - static_cast<double>(from.y)) -
					edge_y * (start_x - static_cast<double>(from.x))) * orientation;
				const double side_b = (edge_x * (end_y - static_cast<double>(from.y)) -
					edge_y * (end_x - static_cast<double>(from.x))) * orientation;

				if (!std::isfinite(side_a) || !std::isfinite(side_b))
				{
					return std::nullopt;
				}
				if (side_a < 0.0 && side_b < 0.0)
				{
					return std::nullopt;
				}
				if (side_a >= 0.0 && side_b >= 0.0)
				{
					continue;
				}

				const double denominator = side_a - side_b;
				const double t = side_a / denominator;
				if (!std::isfinite(t))
				{
					return std::nullopt;
				}
				if (side_a < 0.0)
				{
					if (!entered || t > t_first)
					{
						t_first = t;
						entered = true;
						const double normal_x = edge_y * orientation;
						const double normal_y = -edge_x * orientation;
						const double normal_length = std::hypot(normal_x, normal_y);
						hit_normal = (normal_length > 0.0 && std::isfinite(normal_length))
							? Vector2F(static_cast<float>(normal_x / normal_length),
								static_cast<float>(normal_y / normal_length))
							: Vector2F::zero;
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

			if (!(t_first >= 0.0 && t_first <= 1.0) || !std::isfinite(t_first))
			{
				return std::nullopt;
			}
			const Point2F hit_point(
				static_cast<float>(start_x + (end_x - start_x) * t_first),
				static_cast<float>(start_y + (end_y - start_y) * t_first));
			const float fraction = static_cast<float>(t_first);
			if (!is_finite_point(hit_point) || !is_finite_point(hit_normal) ||
				!std::isfinite(fraction))
			{
				return std::nullopt;
			}
			return ShapeHit{ hit_point, hit_normal, fraction };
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
			return cast_rectangle(start, end, shape.bounding_box());
		case ShapeType::circle:
			return cast_circle(start, end,
				static_cast<const Circle&>(shape));
		case ShapeType::triangle:
		{
			const Triangle& triangle = static_cast<const Triangle&>(shape);
			const std::array<Point2F, 3> vertices = {
				triangle.point_0(), triangle.point_1(), triangle.point_2() };
			return cast_polygon(start, end, vertices,
				triangle_point_intersect(triangle, start));
		}
		case ShapeType::quad:
		{
			const Quad& quad = static_cast<const Quad&>(shape);
			const std::array<Point2F, 4> vertices = {
				quad.point_0(), quad.point_1(), quad.point_2(), quad.point_3() };
			return cast_polygon(start, end, vertices,
				quad_point_intersect(quad, start));
		}
		case ShapeType::rectangle_rotated:
		{
			const RectangleRotated& rotated =
				static_cast<const RectangleRotated&>(shape);
			const std::array<Point2F, 4> vertices = rotated.points();
			return cast_polygon(start, end, vertices,
				point_rectangle_rotated_intersect(start, rotated));
		}
		case ShapeType::none:
			return std::nullopt;
		}
		return std::nullopt;
	}

	bool shape_intersects_rectangle(const Shape& shape,
		const RectangleF& region)
	{
		if (!is_finite_rectangle(region))
		{
			throw std::invalid_argument(
				"shape_intersects_rectangle requires a finite region.");
		}
		if (region.width < 0.0f || region.height < 0.0f)
		{
			return false;
		}

		switch (shape.shape_type())
		{
		case ShapeType::rectangle:
		{
			const RectangleF box = shape.bounding_box();
			if (!is_finite_rectangle(box) || box.width < 0.0f || box.height < 0.0f)
			{
				return false;
			}
			return region.intersects(box);
		}
		case ShapeType::circle:
			return rectangle_circle_intersect(region,
				static_cast<const Circle&>(shape));
		case ShapeType::triangle:
		{
			const Triangle& triangle = static_cast<const Triangle&>(shape);
			const std::array<Point2F, 3> vertices = {
				triangle.point_0(), triangle.point_1(), triangle.point_2() };
			if (!has_nonzero_area(vertices))
			{
				return false;
			}
			return rectangle_triangle_intersect(region, triangle);
		}
		case ShapeType::quad:
		{
			const Quad& quad = static_cast<const Quad&>(shape);
			const std::array<Point2F, 4> vertices = {
				quad.point_0(), quad.point_1(), quad.point_2(), quad.point_3() };
			if (!has_nonzero_area(vertices))
			{
				return false;
			}
			return rectangle_quad_intersect(region, quad);
		}
		case ShapeType::rectangle_rotated:
		{
			const RectangleRotated& rotated =
				static_cast<const RectangleRotated&>(shape);
			if (!has_nonzero_area(rotated.points()))
			{
				return false;
			}
			return rectangle_rotated_rectangle_intersect(region, rotated);
		}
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

		const double seg_min_x = static_cast<double>(std::min(start.x, end.x));
		const double seg_min_y = static_cast<double>(std::min(start.y, end.y));
		const double seg_max_x = static_cast<double>(std::max(start.x, end.x));
		const double seg_max_y = static_cast<double>(std::max(start.y, end.y));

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
				throw std::invalid_argument(
					"segment_cast: collision object has a null shape.");
			}
			if (shape->shape_type() == ShapeType::none)
			{
				throw std::invalid_argument(
					"segment_cast: collision object has unsupported ShapeType::none.");
			}
			const RectangleF box = shape->bounding_box();
			if (is_finite_rectangle(box) && box.width >= 0.0f && box.height >= 0.0f)
			{
				const double box_min_x = static_cast<double>(box.x);
				const double box_max_x = box_min_x + static_cast<double>(box.width);
				const double box_min_y = static_cast<double>(box.y);
				const double box_max_y = box_min_y + static_cast<double>(box.height);
				if (seg_max_x < box_min_x || box_max_x < seg_min_x ||
					seg_max_y < box_min_y || box_max_y < seg_min_y)
				{
					continue;
				}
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
		const double length = std::hypot(
			static_cast<double>(direction.x),
			static_cast<double>(direction.y));
		if (!(length > 0.0) || !std::isfinite(length))
		{
			throw std::invalid_argument(
				"raycast requires a non-zero finite direction.");
		}
		const double unit_x = static_cast<double>(direction.x) / length;
		const double unit_y = static_cast<double>(direction.y) / length;
		const Point2F end(
			static_cast<float>(static_cast<double>(origin.x) +
				unit_x * static_cast<double>(max_distance)),
			static_cast<float>(static_cast<double>(origin.y) +
				unit_y * static_cast<double>(max_distance)));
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
		if (!is_finite_rectangle(region))
		{
			throw std::invalid_argument(
				"query_region requires a finite region.");
		}
		if (region.width < 0.0f || region.height < 0.0f)
		{
			return;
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
				throw std::invalid_argument(
					"query_region: collision object has a null shape.");
			}
			if (shape->shape_type() == ShapeType::none)
			{
				throw std::invalid_argument(
					"query_region: collision object has unsupported ShapeType::none.");
			}
			const RectangleF box = shape->bounding_box();
			if (is_finite_rectangle(box) && box.width >= 0.0f && box.height >= 0.0f &&
				!region.intersects(box))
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
