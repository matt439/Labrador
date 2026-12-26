#include "engine/scene/scene.h"

#include "engine/collision/collision_object.h"
#include "engine/core/diagnostic.h"
#include "engine/core/partitioner.h"
#include "engine/core/thread_pool.h"
#include "engine/render/renderer.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace labrador
{
	namespace
	{
		template <typename T>
		void reserve_geometric(std::vector<T>& vec, size_t needed)
		{
			if (needed <= vec.capacity())
			{
				return;
			}
			const size_t cap = vec.capacity();
			const size_t half = cap / 2u;
			const size_t grown = (half <= vec.max_size() - cap)
				? (cap + half) : vec.max_size();
			vec.reserve(std::max(needed, grown));
		}

		// Moves from `list` what `sorted` names into `deferred`, keeping the
		// order of the rest so destructors never observe a half-transitioned
		// scene.
		template <typename T>
		void extract_named(std::vector<std::unique_ptr<T>>& list,
			const std::vector<const GameObject*>& sorted,
			std::optional<std::vector<std::unique_ptr<T>>>& deferred)
		{
			std::erase_if(list, [&sorted, &deferred](std::unique_ptr<T>& held)
				{
					if (std::binary_search(sorted.begin(), sorted.end(),
						static_cast<const GameObject*>(held.get()),
						std::less<const GameObject*>()))
					{
						if (!deferred.has_value())
						{
							deferred.emplace();
						}
						deferred->push_back(std::move(held));
						return true;
					}
					return false;
				});
		}
	}

	Scene::Scene(ThreadPool* thread_pool, const Partitioner* partitioner) :
		thread_pool_(thread_pool),
		partitioner_(partitioner)
	{
	}

	Scene::~Scene() = default;

	void Scene::remove(const GameObject* object)
	{
		if (object == nullptr || !this->owned_.contains(object))
		{
			throw std::invalid_argument("Scene::remove: the object is not in "
				"this scene - it was never added, or an earlier end_tick() "
				"already removed or retired it.");
		}

		this->removals_.push_back(object);
	}

	std::span<CollisionObject* const> Scene::collision_objects() const
	{
		return this->collidables_;
	}

	std::optional<RayHit> Scene::segment_cast(const Point2F& start,
		const Point2F& end, CollisionMask layer_mask) const
	{
		return labrador::segment_cast(this->collidables_, start, end,
			layer_mask);
	}

	std::optional<RayHit> Scene::raycast(const Point2F& origin,
		const Vector2F& direction, float max_distance,
		CollisionMask layer_mask) const
	{
		return labrador::raycast(this->collidables_, origin, direction,
			max_distance, layer_mask);
	}

	void Scene::query_region(const RectangleF& region,
		std::vector<CollisionObject*>& results,
		CollisionMask layer_mask) const
	{
		labrador::query_region(this->collidables_, region, results, layer_mask);
	}

	void Scene::clear_views()
	{
		this->views_.clear();
	}

	void Scene::add_view(const Viewport& viewport, const Camera& camera)
	{
		this->views_.push_back(View{ viewport, camera });
	}

	int Scene::view_count() const
	{
		return static_cast<int>(this->views_.size());
	}

	const Scene::View& Scene::view(int index) const
	{
		if (index < 0 || static_cast<size_t>(index) >= this->views_.size())
		{
			throw std::out_of_range("Scene::view(" + std::to_string(index) +
				") - this scene has " + std::to_string(this->views_.size()) +
				" views.");
		}
		return this->views_[static_cast<size_t>(index)];
	}

	void Scene::set_bounds(const RectangleF& bounds)
	{
		if (!std::isfinite(bounds.x) || !std::isfinite(bounds.y) ||
			!std::isfinite(bounds.width) || !std::isfinite(bounds.height) ||
			!std::isfinite(bounds.right()) || !std::isfinite(bounds.bottom()))
		{
			throw std::invalid_argument(
				"Scene::set_bounds requires finite bounds.");
		}
		this->bounds_ = bounds;
	}

	const std::optional<RectangleF>& Scene::bounds() const
	{
		return this->bounds_;
	}

	bool Scene::in_bounds(const CollisionObject& object) const
	{
		object.validate_finite_shape();
		if (!this->bounds_.has_value())
		{
			return true;
		}
		return this->bounds_->intersects(object.shape()->bounding_box());
	}

	void Scene::update(float dt)
	{
		// Collision objects, then plain objects, each in insertion order:
		// scene.h states it as contract, and end_tick()'s stable erasure and
		// appended adds are what keep it.
		for (const std::unique_ptr<CollisionObject>& object :
			this->collision_objects_)
		{
			object->update(dt);
		}

		for (const std::unique_ptr<GameObject>& object : this->objects_)
		{
			object->update(dt);
		}
	}

	void Scene::resolve()
	{
		if (this->in_dispatch_)
		{
			throw std::logic_error(
				"Scene::resolve() cannot be reentered during contact dispatch.");
		}
		find_contacts(this->collidables_, this->contacts_,
			&this->broad_phase_);
		struct DispatchGuard
		{
			bool& active;
			explicit DispatchGuard(bool& flag) noexcept : active(flag)
			{
				this->active = true;
			}
			~DispatchGuard() noexcept
			{
				this->active = false;
			}
		};
		const DispatchGuard guard(this->in_dispatch_);
		dispatch_contacts(this->contacts_);
	}

	std::span<const Contact> Scene::contacts() const
	{
		return this->contacts_;
	}

	void Scene::end_tick()
	{
		if (this->in_dispatch_)
		{
			throw std::logic_error(
				"Scene::end_tick() cannot be called during contact dispatch.");
		}
		// Contacts borrow their participants. Expire the whole tick's snapshot
		// before any participant can be destroyed, even when none retires.
		this->contacts_.clear();

		// Sort requests before checking who will survive. std::less orders
		// unrelated pointers; requested removals may discard invalid objects,
		// including still-pending additions.
		std::sort(this->removals_.begin(), this->removals_.end(),
			std::less<const GameObject*>());
		const auto validate = [this](const std::unique_ptr<CollisionObject>& object)
		{
			if (!object->for_deletion() && !std::binary_search(
				this->removals_.begin(), this->removals_.end(),
				static_cast<const GameObject*>(object.get()), std::less<const GameObject*>()))
			{
				object->validate_finite_shape();
			}
		};
		for (const std::unique_ptr<CollisionObject>& object : this->collision_objects_)
		{
			validate(object);
		}
		for (const std::unique_ptr<CollisionObject>& object : this->pending_collision_objects_)
		{
			validate(object);
		}

		// Reserve destination storage before mutating deletion flags or
		// destroying retired/removed objects so moving pending additions and
		// rebuilding collidables_ cannot throw and leave partial mutations.
		// Geometric growth avoids O(N^2) churn across incremental spawns (T8).
		reserve_geometric(this->objects_,
			this->objects_.size() + this->pending_objects_.size());
		reserve_geometric(this->collision_objects_,
			this->collision_objects_.size() + this->pending_collision_objects_.size());
		reserve_geometric(this->collidables_,
			this->collision_objects_.size() + this->pending_collision_objects_.size());

		// Mark out-of-bounds objects for the same retirement pass as explicit
		// requests. Each collision object decides whether it records the flag.
		if (this->bounds_.has_value())
		{
			for (const std::unique_ptr<CollisionObject>& object :
				this->collision_objects_)
			{
				if (!object->for_deletion() &&
					!std::binary_search(this->removals_.begin(), this->removals_.end(),
						static_cast<const GameObject*>(object.get()), std::less<const GameObject*>()) &&
					!this->bounds_->intersects(object->shape()->bounding_box()))
				{
					object->set_for_deletion(true);
				}
			}
		}

		// Defer destroying retired and removed objects until owned_,
		// removals_, pending vectors, and collidables_ are all consistent so a
		// destructor calling into this Scene sees a valid state. Using
		// std::optional avoids MSVC debug-STL proxy allocations on steady-state
		// ticks when nothing retires or is removed.
		std::optional<std::vector<std::unique_ptr<CollisionObject>>>
			deferred_colliders;
		std::optional<std::vector<std::unique_ptr<GameObject>>>
			deferred_objects;

		// Keep survivors in insertion order: Scene::draw uses that order for
		// layering, so a removal must not reorder later draws. Stable erasure
		// preserves the pass's linear complexity.
		const auto retire = [this, &deferred_colliders](
			std::unique_ptr<CollisionObject>& object)
		{
			if (object->for_deletion())
			{
				this->owned_.erase(
					static_cast<const GameObject*>(object.get()));
				if (!deferred_colliders.has_value())
				{
					deferred_colliders.emplace();
				}
				deferred_colliders->push_back(std::move(object));
				return true;
			}
			return false;
		};
		std::erase_if(this->collision_objects_, retire);
		std::erase_if(this->pending_collision_objects_, retire);

		// The removals. Sorted once so each list is one pass of binary
		// searches, and std::erase_if so the plain objects keep the order they
		// draw in. A pending object removed in its own tick goes here too,
		// before the adds below could admit it.
		if (!this->removals_.empty())
		{
			for (const GameObject* removed : this->removals_)
			{
				this->owned_.erase(removed);
			}
			extract_named(this->objects_, this->removals_, deferred_objects);
			extract_named(this->collision_objects_, this->removals_,
				deferred_colliders);
			extract_named(this->pending_objects_, this->removals_,
				deferred_objects);
			extract_named(this->pending_collision_objects_, this->removals_,
				deferred_colliders);
			this->removals_.clear();
		}

		// The pending adds, last.
		for (std::unique_ptr<GameObject>& object : this->pending_objects_)
		{
			this->objects_.push_back(std::move(object));
		}
		this->pending_objects_.clear();

		for (std::unique_ptr<CollisionObject>& object :
			this->pending_collision_objects_)
		{
			this->collision_objects_.push_back(std::move(object));
		}
		this->pending_collision_objects_.clear();

		// Rebuild the sweep's borrowed pointers after the owning list changes.
		// end_tick() is the only phase that inserts or removes those objects.
		this->collidables_.clear();
		for (const std::unique_ptr<CollisionObject>& object :
			this->collision_objects_)
		{
			this->collidables_.push_back(object.get());
		}

#ifndef NDEBUG
		this->warned_unadmitted_draw_.store(false, std::memory_order_relaxed);
#endif
	}

	void Scene::draw(Renderer& renderer, const ViewOverlay& overlay) const
	{
#ifndef NDEBUG
		if (this->objects_.empty() && this->collision_objects_.empty() &&
			(!this->pending_objects_.empty() ||
				!this->pending_collision_objects_.empty()) &&
			!this->warned_unadmitted_draw_.exchange(
				true, std::memory_order_relaxed))
		{
			report_diagnostic(
				"Scene::draw: objects are queued in pending additions with "
				"none admitted yet; call Scene::end_tick() after Scene::add() "
				"in init().");
		}
#endif
		const int count = static_cast<int>(this->views_.size());
		if (count == 0) return;
		const int current_views = renderer.view_count();
		const int offset = (current_views > 0 &&
			renderer.view_target(current_views - 1).valid())
			? current_views
			: std::max(0, current_views - 1);
		renderer.set_view_count(offset + count);

		// One view needs no fan-out. Either null dependency selects the calling
		// thread for every view. The game chooses this dial: a useful parallel
		// crossover depends on the workload and machine, so an object-count
		// threshold would embed policy here (T1; docs/design/PHILOSOPHY.md,
		// Performance). bench/fanout_bench_null.cpp owns the measurement.
		if (count <= 1 || this->thread_pool_ == nullptr ||
			this->partitioner_ == nullptr)
		{
			this->draw_views(0, count, offset, renderer, overlay);
			return;
		}

		std::vector<std::pair<int, int>>& ranges = this->draw_ranges_;
		this->partitioner_->partition(count,
			this->thread_pool_->max_num_threads(), ranges);

		struct DrawBatchContext
		{
			const Scene* scene;
			int offset;
			Renderer* renderer;
			const ViewOverlay* overlay;
		};
		struct DrawBatchTask
		{
			const DrawBatchContext* context;
			size_t range_index;

			void operator()() const
			{
				const std::pair<int, int>& range =
					this->context->scene->draw_ranges_[this->range_index];
				this->context->scene->draw_views(range.first, range.second,
					this->context->offset, *this->context->renderer,
					*this->context->overlay);
			}
		};
		static_assert(sizeof(DrawBatchTask) <= sizeof(void*) * 2,
			"Scene::draw task must fit std::function small-object storage across platforms.");
		static_assert(std::is_nothrow_move_constructible_v<DrawBatchTask>,
			"Scene::draw task must be nothrow-move-constructible for std::function SBO.");
		const DrawBatchContext context{ this, offset, &renderer, &overlay };

		try
		{
			for (size_t i = 0; i < ranges.size(); ++i)
			{
				this->thread_pool_->add_task(DrawBatchTask{ &context, i });
			}
		}
		catch (...)
		{
			// Submitted callbacks borrow this scene, renderer and overlay. They
			// must finish before the failed submission unwinds those lifetimes.
			try
			{
				this->thread_pool_->wait_for_tasks_to_complete();
			}
			catch (...)
			{
				// The wait drains every callback before reporting a task error.
				// Preserve the submission failure that brought us here.
			}
			throw;
		}

		this->thread_pool_->wait_for_tasks_to_complete();
	}

	void Scene::draw_views(int start, int end, int offset, Renderer& renderer,
		const ViewOverlay& overlay) const
	{
		for (int i = start; i < end; i++)
		{
			const View& view = this->views_[static_cast<size_t>(i)];

			if (!std::isfinite(view.camera.translation.x) ||
				!std::isfinite(view.camera.translation.y))
			{
				throw std::invalid_argument(
					"Scene::draw: view camera translation must be finite.");
			}
			// Validate viewport finiteness consistently across all backends
			// and widen the cull extent to cover the rasterized pixel_rect().
			const RectangleI pixels = view.viewport.pixel_rect();
			const Viewport cull_viewport(
				view.viewport.x,
				view.viewport.y,
				std::max(view.viewport.width, static_cast<float>(pixels.width)),
				std::max(view.viewport.height, static_cast<float>(pixels.height)),
				view.viewport.min_depth,
				view.viewport.max_depth);

			DrawList list = renderer.view(offset + i);
			list.set_viewport(view.viewport);
			list.set_camera(view.camera);
			// Clear inherited scissor and filter state when reusing a prior
			// scene's final default-target view slot (a zero-flush no-op when
			// already at defaults).
			list.clear_clip_rect();
			list.set_filter(TextureFilter::point);

			// Invert this view's camera transform to find its world-space region:
			// camera translation plus pane dimensions divided by scale.
			const RectangleF visible =
				view.camera.visible_rectangle(cull_viewport);

			// Cull both object lists for every view. Drawables provide conservative
			// extents for this camera's world units per pixel, including any
			// zoom-dependent growth (docs/design/PHILOSOPHY.md, Simulation and rendering).
			for (const std::unique_ptr<GameObject>& object : this->objects_)
			{
				if (object->cull_bounds(1.0f / view.camera.scale).intersects(visible))
				{
					object->draw(list);
				}
			}

			for (const std::unique_ptr<CollisionObject>& object :
				this->collision_objects_)
			{
				if (object->cull_bounds(1.0f / view.camera.scale).intersects(visible))
				{
					object->draw(list);
				}
			}

			if (overlay)
			{
				overlay(i, list);
			}
		}
	}
}
