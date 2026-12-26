#pragma once

#include "engine/math/rectanglef.h"

#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace labrador
{
	class CollisionObject;

	// Which pairs are worth measuring.
	//
	// PHILOSOPHY's Collision section promises this. Without it the pair
	// enumeration is all-pairs, O(n^2) in the object count, and bench/ says
	// what that costs: on a release build, an all-pairs Scene::resolve is
	// 25 us at 64 objects, 380 us at 256, 6.1 ms at 1,024 and 106 ms at
	// 4,096 - which is six times the whole 60 Hz frame budget, from one call,
	// at an object count a 2D engine has no business finding difficult.
	//
	// The same benchmark is why there is no spatial index in front of the
	// *render* cull. That loop is 6.2 ns per object and flat from 64 to
	// 4,096 - 102 us for four views over four thousand objects, well under
	// one percent of a frame. An index there would be ceremony.
	//
	// WHY A UNIFORM GRID. The world it is built for is a plane of static
	// geometry of broadly similar size, mostly not touching, with characters
	// and projectiles moving through it. That is the case a uniform grid is
	// best at and a tree is worst at: no rebalancing, no per-frame allocation
	// once the buffers are warm, and cell membership is arithmetic rather than
	// a descent. Where it degrades - one object far larger than the rest - it
	// degrades towards the all-pairs sweep rather than towards anything worse,
	// and the large-object list below bounds even that.
	//
	// WHAT IT GUARANTEES. Exactly the pairs the all-pairs sweep considers,
	// minus ones whose bounding boxes cannot overlap, in the same ascending
	// (a, b) index order. Same order matters: a contact list is a value the
	// game reads, and dispatch re-measures each pair in list order, so a
	// different order is a different resolution. tests/collision asserts the
	// two enumerations agree object-for-object on randomised scenes.
	//
	// That includes boxes no grid cell can hold. A bounding box with a NaN
	// field intersects nothing, so it forms no pair. One with an infinite
	// field or a negative extent is tested against every other object, as
	// an oversized object is, and cell coordinates beyond the 32-bit range
	// clamp to its edge.
	// This low-level enumeration remains total for those boxes; find_contacts
	// validates colliders' defining fields before entering either enumeration.
	class BroadPhase
	{
	public:
		BroadPhase();

		// Fills `pairs` with the index pairs worth measuring, ascending by
		// first index then second, with no duplicates.
		//
		// `pairs` is cleared and reused, and so is every buffer inside this
		// object - which is what makes the steady state allocation-free
		// (PHILOSOPHY, Performance: per-frame code performs no heap
		// allocation). Objects flagged for deletion are skipped here rather
		// than by the caller, because a pair that cannot produce a contact
		// should not reach the grid at all.
		void find_pairs(std::span<CollisionObject* const> objects,
			std::vector<std::pair<int, int>>& pairs);

		// Like find_pairs, but also pre-filters candidates by collision layer
		// and mask (layers_collide) before emitting pairs. Used by
		// find_contacts so non-colliding layers never reach sort/unique or
		// narrow phase.
		void find_colliding_pairs(std::span<CollisionObject* const> objects,
			std::vector<std::pair<int, int>>& pairs);

		// The cell edge the last call chose, in world units. For tests and for
		// anyone wondering why a scene got slow.
		float cell_size() const;

		// How many objects the last call put in the large-object list - the
		// ones whose bounding box covers so much of the grid that indexing
		// them costs more than testing them against everything, or that no
		// cell range describes.
		int large_object_count() const;

		// The pair list this object keeps across frames, so find_contacts has
		// somewhere allocation-free to receive one. A caller driving
		// find_pairs itself may pass its own vector instead.
		std::vector<std::pair<int, int>>& pairs_buffer();

		// Clears `indices` and appends the caller-index of every live object
		// from the last find_pairs / find_colliding_pairs call whose bounding
		// box intersects `region`, in ascending index order. Const and
		// allocation-free once `indices` has capacity.
		void query_aabb(const RectangleF& region,
			std::vector<int>& indices) const;

	private:
		// Cells are addressed by a packed pair of 32-bit signed coordinates,
		// so the grid is sparse and the world needs no origin or extent.
		using CellKey = uint64_t;

		struct Entry
		{
			CellKey key = 0;
			int index = 0;
		};

		// find_pairs / find_colliding_pairs steps, in the order they run.
		void find_pairs_impl(std::span<CollisionObject* const> objects,
			std::vector<std::pair<int, int>>& pairs, bool filter_layers);
		void clear_buffers();
		void collect_candidates(std::span<CollisionObject* const> objects,
			bool collect_layers);
		void choose_cell_size();
		void index_cells();
		void append_cell_pairs(std::vector<std::pair<int, int>>& pairs,
			bool filter_layers) const;
		void append_large_pairs(std::vector<std::pair<int, int>>& pairs,
			bool filter_layers) const;

		// Sorted by key, so every cell's members are a contiguous run.
		std::vector<Entry> entries_;

		// Objects the grid refused, tested against every other object.
		std::vector<int> large_;

		// Live objects, in the caller's indexing.
		std::vector<int> candidates_;
		std::vector<RectangleF> boxes_;
		std::vector<uint32_t> layers_;
		std::vector<uint32_t> masks_;

		// Scratch storage for median cell-size selection, avoiding per-frame
		// allocation once warmed.
		std::vector<float> extents_;

		// Kept here so find_contacts allocates nothing per frame.
		std::vector<std::pair<int, int>> pairs_;

		float cell_size_ = 0.0f;
	};
}
