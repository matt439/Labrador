#pragma once

#include "engine/collision/collision_layer.h"
#include "engine/collision/collision_object.h"
#include "engine/math/rectanglef.h"
#include "engine/math/shape.h"
#include "engine/math/vector2f.h"

#include <optional>
#include <span>
#include <vector>

namespace labrador
{
	// The earliest point where a directed segment [start, end] hits a shape.
	// `fraction` is in [0, 1] along (end - start). If `start` lies inside or
	// on the shape, `fraction` is 0, `point` is `start`, and `normal` is zero.
	struct ShapeHit
	{
		Point2F point = Vector2F::zero;
		Vector2F normal = Vector2F::zero;
		float fraction = 0.0f;
	};

	// The earliest hit against a span of CollisionObjects. `object` is
	// borrowed from the caller's list and expires if that object is later
	// removed or retired.
	struct RayHit
	{
		CollisionObject* object = nullptr;
		Point2F point = Vector2F::zero;
		Vector2F normal = Vector2F::zero;
		float fraction = 0.0f;
	};

	// Casts the finite segment [start, end] against `shape` across all engine
	// ShapeTypes (ShapeType::none and invalid shapes miss). Throws
	// std::invalid_argument if either endpoint is non-finite.
	std::optional<ShapeHit> segment_cast_shape(const Point2F& start,
		const Point2F& end, const Shape& shape);

	// True if `shape` intersects `region`. Throws std::invalid_argument if
	// `region` has any non-finite field.
	bool shape_intersects_rectangle(const Shape& shape,
		const RectangleF& region);

	// Casts [start, end] against every live object in `objects` whose layer
	// intersects `layer_mask`, returning the earliest hit (ties broken by
	// object order). Throws std::invalid_argument for non-finite endpoints, or
	// if a live, layer-matching object returns shape() == nullptr or
	// ShapeType::none (null, retired, and masked-out objects are skipped first).
	std::optional<RayHit> segment_cast(
		std::span<CollisionObject* const> objects,
		const Point2F& start,
		const Point2F& end,
		CollisionMask layer_mask = all_collision_layers);

	// Casts a ray from `origin` along `direction` up to `max_distance` against
	// `objects`. Throws std::invalid_argument for non-finite inputs, zero
	// direction, negative max_distance, an overflowed ray end point, or a
	// live, layer-matching object with shape() == nullptr or ShapeType::none
	// (via segment_cast).
	std::optional<RayHit> raycast(
		std::span<CollisionObject* const> objects,
		const Point2F& origin,
		const Vector2F& direction,
		float max_distance,
		CollisionMask layer_mask = all_collision_layers);

	// Clears `results` and appends every live object in `objects` matching
	// `layer_mask` whose shape intersects `region`, in object order. Reuses
	// `results`' capacity so steady-state calls allocate nothing. Throws
	// std::invalid_argument if `region` is non-finite (including overflowed
	// right()/bottom()), or if a live, layer-matching object returns
	// shape() == nullptr or ShapeType::none (skipped for negative-extent
	// regions and null, retired, or masked-out objects).
	void query_region(
		std::span<CollisionObject* const> objects,
		const RectangleF& region,
		std::vector<CollisionObject*>& results,
		CollisionMask layer_mask = all_collision_layers);
}
