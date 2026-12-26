#pragma once

#include "engine/collision/broad_phase.h"
#include "engine/collision/collision_object.h"
#include "engine/collision/contacts.h"
#include "engine/collision/queries.h"
#include "engine/core/game_object.h"
#include "engine/math/rectanglef.h"
#include "engine/render/camera.h"
#include "engine/render/viewport.h"

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

namespace labrador
{
	class DrawList;
	class Partitioner;
	class Renderer;
	class ThreadPool;

	// What is in the world, where the world is seen from, and the four phases
	// that step it and draw it.
	//
	// The scene is the mechanism every game needs: the objects and their
	// loops, the collision sweep and the per-view render fan-out. What a level
	// means - its rules, its timers, its music, its HUD - is the game's, so a
	// game's level is a class of its own that owns a Scene (PHILOSOPHY,
	// Structural types).
	//
	// IT IS ITS OWN MODULE, AND NOT PART OF engine/core/. A scene owns
	// collision objects and sweeps them, so it depends on `collision` - and
	// `collision` depends on `core` (CollisionObject is a GameObject), so a
	// scene in core would close a cycle the module table forbids. It also
	// drives the renderer, and `core` may depend on math alone. The arrows
	// here point one way, at core, math, collision and render, which is the
	// shape `ui` has for the same reason (ARCHITECTURE, Modules).
	//
	// WHAT IS DELIBERATELY NOT HERE. No ViewportManager, no camera follow, no
	// ResolutionManager, no RenderResources. Where the panes are, how a camera
	// follows a player and what filtering the pixels want are all policy, and
	// policy belongs to the client (T1) - which is why the view list below is
	// something the game fills rather than something the scene computes.
	class Scene
	{
	public:
		// Where a view lands on the back buffer, and the mapping from world to
		// it.
		//
		// CONSTRAINT: the unit of work is a view (engine/render/renderer.h).
		// The render workers do not own disjoint slices of the object list -
		// every worker enters draw() on the same object at the same time, which
		// is why GameObject::draw is const. This struct is the thing they own
		// disjointly instead.
		//
		// A view is not a player. Split-screen is one view per player, but a
		// title screen is a view with nobody behind it, so the scene keeps the
		// list and the game decides what fills it.
		struct View
		{
			Viewport viewport;
			Camera camera = Camera::default_camera;
		};

		// Whatever the game draws over a view once the world is in it: a HUD, a
		// split-screen divider, a countdown, a debug overlay.
		//
		// It is a parameter to draw() rather than a registered list of overlay
		// objects, because an overlay is not an object in the world - it is not
		// culled, it is not swept, and it wants a different camera (usually the
		// identity, since a HUD is laid out in its own pane's coordinates).
		// Registering it would mean a second list with a second set of rules,
		// and the rules are the game's.
		//
		// It runs on the worker that owns that view, so it is held to the same
		// contract draw() is: a pure read of the game's own state. `view_index`
		// is an index into this scene's view list, and the game filled that
		// list, so it is the game's own ordering coming back. The list arrives
		// as the world objects left it - the view's own camera and viewport,
		// unless a draw() set others - and an overlay that sets the identity
		// camera for a HUD reads the identity back from DrawList::camera()
		// after that.
		using ViewOverlay = std::function<void(int view_index, DrawList& list)>;

		// Borrowed, both of them: the shell owns the pool and outlives every
		// scene. They are the fan-out and nothing else - a scene with one view
		// touches neither.
		//
		// Either may be nullptr, and then every view is drawn on the calling
		// thread. That pair is the dial: below a few hundred objects, dividing
		// the views across workers costs more than the work it divides, and only
		// the game knows its own counts (PHILOSOPHY, Performance).
		explicit Scene(ThreadPool* thread_pool = nullptr,
			const Partitioner* partitioner = nullptr);
		~Scene();

		Scene(const Scene&) = delete;
		Scene& operator=(const Scene&) = delete;

		// Takes ownership, and does not insert yet: the object is pending until
		// the next end_tick().
		// A pending collider's defining fields are validated by that end_tick(),
		// before admission. Invalid data throws there and leaves it pending;
		// the returned pointer can repair it, or remove() can discard it.
		//
		// Deferral is not tidiness. Objects enter the world mid-tick - a weapon
		// fires, a piece spawns - from inside an update() the scene is running,
		// and a push into the list being walked invalidates the iterator
		// walking it.
		//
		// The returned pointer is valid immediately, and is the object's own
		// type rather than the list's - it is what a caller that needs to keep
		// speaking to the object holds. It stops being valid when the object
		// leaves the scene, which happens two ways. remove() takes out any
		// object at the end_tick() after it is asked. And a collision object
		// is retired by the first end_tick() after its insertion that finds
		// for_deletion() answering true; set_for_deletion(true) is a request
		// that leads there only if the object records it - the default
		// ignores it, as fixed geometry should. An object nobody removes, and
		// a collision object that keeps that default, lives as long as the
		// scene.
		//
		// One name and not two, because a collision object is both: it derives
		// from CollisionObject, which derives from GameObject, so an overload
		// pair would be ambiguous at every call that names a concrete type.
		// Which list an object joins is a property of the object, so the object
		// decides it - here, at compile time, with no runtime test and no
		// dynamic_cast.
		template <typename T>
		T* add(std::unique_ptr<T> object)
		{
			T* result = object.get();
			if (result == nullptr)
			{
				throw std::invalid_argument("Scene::add: null object.");
			}

			this->owned_.insert(static_cast<const GameObject*>(result));
			try
			{
				if constexpr (std::is_base_of_v<CollisionObject, T>)
				{
					this->pending_collision_objects_.push_back(std::move(object));
				}
				else
				{
					static_assert(std::is_base_of_v<GameObject, T>,
						"Scene::add takes a GameObject.");
					this->pending_objects_.push_back(std::move(object));
				}
			}
			catch (...)
			{
				this->owned_.erase(static_cast<const GameObject*>(result));
				throw;
			}

			return result;
		}

		// Takes `object` out of the scene at the next end_tick(), and destroys
		// it there - a score that has floated away, a decoration whose time is
		// up. Any object add() returned, collision objects included, and one
		// still pending: an object added and removed in the same tick is never
		// admitted.
		//
		// Deferred for the reason add() is: the call comes from inside an
		// update() the scene is walking, often the object's own. Until that
		// end_tick() the object updates, draws and collides as before.
		//
		// The survivors keep their order, so what draws over what among the
		// plain objects - insertion order - is unchanged by a removal. Asking
		// twice before the tick ends is asking once.
		//
		// Throws std::invalid_argument for nullptr or an object this scene
		// does not hold, which includes one a previous end_tick() already
		// removed or retired: a pointer the game should no longer have.
		// Ownership is checked in O(1); removal itself still runs at
		// end_tick() so survivors keep their draw order.
		void remove(const GameObject* object);

		// Every collision object currently in the world, in the order they
		// were added, which is the order they draw in.
		//
		// This is what the sweep is handed, so it exists either way; exposing
		// it costs nothing and saves the game keeping a parallel list of its
		// own. What the game wants it for is the questions only the game can
		// ask - "how many of these are still standing" - and the answer to
		// those is a walk, once, not a virtual on the object.
		//
		// The borrowed span and its iterators expire at the next end_tick() or
		// scene destruction. A copied pointer borrows its particular object
		// until that object is removed, retired or destroyed with the scene.
		std::span<CollisionObject* const> collision_objects() const;

		// Spatial queries against this scene's live collision objects
		// (engine/collision/queries.h).
		std::optional<RayHit> segment_cast(const Point2F& start,
			const Point2F& end,
			CollisionMask layer_mask = all_collision_layers) const;
		std::optional<RayHit> raycast(const Point2F& origin,
			const Vector2F& direction,
			float max_distance,
			CollisionMask layer_mask = all_collision_layers) const;
		void query_region(const RectangleF& region,
			std::vector<CollisionObject*>& results,
			CollisionMask layer_mask = all_collision_layers) const;

		// The view list, refilled by the game each tick.
		//
		// Each tick and not each frame: draw() is const, because it is a pure
		// read from every worker at once. A camera that follows a player is
		// therefore chosen where the player moved, in update().
		void clear_views();
		void add_view(const Viewport& viewport,
			const Camera& camera = Camera::default_camera);

		int view_count() const;

		// Throws std::out_of_range outside the current count.
		const View& view(int index) const;

		// The world's extent. Collision objects whose shape leaves it are
		// retired at the end of the tick.
		//
		// Optional, and unset by default: a menu has no edges to fall off. A
		// projectile that leaves the level is ordinary - it missed - so this is
		// retirement and not an error. An object the game cannot afford to lose
		// this way says so by ignoring set_for_deletion(), which is the default
		// for anything that is part of the fixed geometry. Throws
		// std::invalid_argument if `bounds` has any non-finite field or
		// overflowed right()/bottom().
		void set_bounds(const RectangleF& bounds);
		const std::optional<RectangleF>& bounds() const;

		// Whether the object is inside the bounds above, which is always true
		// while they are unset. Validates the object's defining fields first,
		// even without bounds; invalid data throws std::invalid_argument.
		// Public because "my player left the world" is a
		// simulation failure the game wants to report loudly rather than a
		// retirement it wants performed quietly, and both readings come off the
		// same rectangle.
		bool in_bounds(const CollisionObject& object) const;

		// PHASE 1. Steps every object in the world, once.
		//
		// THE ORDER IS FIXED: the collision objects in the order they were
		// added, then the plain objects in the order they were added. So a
		// plain object's update() reads every collision object where this
		// tick's step left it, and a collision object reads the plain objects
		// where the previous tick left them. Neither a retirement nor a
		// remove() reorders what is left. This is not the order draw() uses,
		// which puts the plain objects first.
		//
		// The world is what the last end_tick() left. An object added during
		// this call is not stepped by it: it joins the end of its kind at the
		// next end_tick(). An object removed or flagged for deletion during
		// this call is still in the world, and is stepped when its turn comes.
		void update(float dt);

		// PHASE 2. Measures every overlapping pair and tells both participants.
		//
		// The contacts are a value list, readable afterwards - which is the
		// reason find_contacts fills a vector instead of firing a callback from
		// inside the sweep, and the reason there is no event bus here. A test
		// asserts on the list; a game that wants to know what touched what this
		// frame reads it before end_tick(). The span and copied participant
		// pointers are borrowed only until the next resolve(), end_tick(), or
		// scene destruction. end_tick() clears all contacts, including pairs
		// whose participants survive; inspection after it needs copied values
		// such as geometry, not participant pointers.
		// Validates all live colliders before finding contacts, including lone
		// and masked objects. Invalid input on entry throws std::invalid_argument
		// with an empty contact list and no callbacks. Dispatch revalidates each pair;
		// if a callback corrupts geometry, earlier callback effects remain.
		// Pairs follow collision-object registration order: (0,1), (0,2), ...,
		// then (1,2), ... . Surviving registration order stays stable across
		// end_tick removals; additions append. Before each surviving pair, one
		// fresh measurement is taken, then the earlier participant and later
		// participant receive it with opposite normals. Responses may mutate
		// either object. Retirement during that pair does not suppress its
		// second half; pairs reached while either object is retired are skipped.
		// contacts() still describes pre-response overlaps, including skipped
		// pairs. New overlaps created by a response wait for another resolve().
		// Layer/mask changes also affect the next find, not this list's membership.
		// Both participants remain owned until end_tick. Inside a response,
		// add queues admission and remove queues removal. Removing an object
		// leaves it eligible for later pairs. Do not destroy objects, reenter
		// resolve(), or call end_tick() during dispatch. Participant references
		// borrow those owned objects. Callback normal references last for the call.
		void resolve();
		std::span<const Contact> contacts() const;

		// PHASE 3 is the game's, and it has no function on this class.
		//
		// Between resolution and the end of the tick is where a game does what
		// depends on where the contacts left things: a weapon moved to follow
		// the body a contact just pushed, or the rectangle next tick's sweep
		// measures movement against. A virtual on GameObject would name that
		// phase for everyone, at the price of a call with an empty body on
		// every object of every tick to serve the few that need it, which is
		// the frame-loop tax T8 refuses. A game that wants the phase writes a
		// loop over the objects it already holds pointers to, between
		// resolve() and end_tick(), and the ordering is lexical and visible
		// where a hook's would not be.

		// PHASE 4. Applies everything that was waiting for the tick to be over:
		// the bounds sweep, then the retirements and the removals, then the
		// pending adds.
		//
		// That order is the whole of it. Retiring before inserting means an
		// object cannot be born already flagged by a sweep that ran before it
		// existed, and inserting last means this tick's spawns are first swept
		// by the next tick - a projectile does not collide on the frame it
		// leaves the muzzle.
		//
		// A scene that has just been populated has a tick to end before it has
		// had one, because the frame drawn before the first update() is a real
		// frame. Whoever fills the scene calls this once.
		//
		// Contacts expire first. Before bounds checks, retirement or admission,
		// validates live and pending colliders unless already flagged or named
		// in remove(). Invalid data throws std::invalid_argument; ownership,
		// pending additions and removal requests remain, with no new deletion
		// flags. Repair or remove the invalid object and retry end_tick().
		void end_tick();

		// Appends this scene after earlier draws in the frame. Its first view
		// reuses the final declared renderer view when that view targets the
		// default buffer, preserving its earlier draws; if that view targets
		// a game-owned offscreen render target, Scene::draw allocates a new
		// slot instead (adding one slot to required capacity). Additional
		// views occupy new slots. A fullscreen overlay therefore needs no
		// extra capacity after a default-target view. Multiple multiview
		// scenes need capacity for 1 + sum(scene.view_count() - 1) (plus one
		// for each scene that follows an offscreen-target view). Submission
		// follows scene order, then each scene's view order; overlay callback
		// indices stay local. An empty scene leaves the existing frame alone.
		//
		// Fills each one: resets clip_rect and texture filter to point, sets
		// that view's viewport and camera, draws the world culled to what that
		// view can see, then calls the game's overlay over it.
		//
		// WHAT DRAWS OVER WHAT IS THIS ORDER, because the seam reads no depth
		// and a later draw covers an earlier one (DrawList::draw_sprite). In
		// each view: the plain objects in the order they were added, then the
		// collision objects in the order they were added, then the overlay;
		// and a scene drawn later covers this one. Neither a retirement nor a
		// remove() reorders what is left. So a background is added first, and
		// a decoration that must cover the collision objects is the overlay or
		// a later scene, which is a foreground layer and costs nothing per
		// frame.
		//
		// The fan-out is here and nowhere else, because hand-written copies of
		// it diverge. It is a scene function rather than a general parallel-for
		// on ThreadPool because what it parallelises is views, which is a thing
		// only a scene knows it has.
		//
		// Unlike an object's draw(), this is not entered by several threads
		// at once: it is the fan-out's single caller, and it keeps the view
		// ranges it hands to workers in a buffer reused across frames. Call it
		// from one thread at a time.
		void draw(Renderer& renderer, const ViewOverlay& overlay = {}) const;

	private:
		// One worker's share of the views. Every worker on a different range,
		// all of them reading the same objects.
		void draw_views(int start, int end, int offset, Renderer& renderer,
			const ViewOverlay& overlay) const;

		std::vector<std::unique_ptr<GameObject>> objects_;
		std::vector<std::unique_ptr<CollisionObject>> collision_objects_;

		std::vector<std::unique_ptr<GameObject>> pending_objects_;
		std::vector<std::unique_ptr<CollisionObject>> pending_collision_objects_;

		// What remove() was asked for this tick. Empty on almost every tick,
		// and end_tick() does nothing with it then.
		std::vector<const GameObject*> removals_;

		// Every live or pending object currently owned by this scene, so
		// remove() checks ownership in O(1).
		std::unordered_set<const GameObject*> owned_;

		// The collision objects as bare pointers, which is what the sweep takes
		// and what collision_objects() hands out. Rebuilt in end_tick(), the
		// only phase that changes the list, and not per frame.
		std::vector<CollisionObject*> collidables_;

		// Kept across ticks so a busy frame allocates nothing after the first.
		std::vector<Contact> contacts_;

		// Which pairs are worth measuring. A member rather than a local so
		// that its buffers survive the frame, which is what keeps resolve()
		// allocation-free once it is warm.
		BroadPhase broad_phase_;

		std::vector<View> views_;

		std::optional<RectangleF> bounds_;

		ThreadPool* thread_pool_ = nullptr;
		const Partitioner* partitioner_ = nullptr;

		// The view ranges draw() hands to workers. Kept across frames so a
		// split-screen frame allocates nothing after the first. Mutable
		// because draw() is const to the world it reads; the buffer is
		// scratch owned by the one thread driving the fan-out, never read by
		// a worker.
		mutable std::vector<std::pair<int, int>> draw_ranges_;

		bool in_dispatch_ = false;

#ifndef NDEBUG
		// One-shot diagnostic guard when draw() runs with pending additions
		// and zero admitted objects (missing Scene::end_tick() after init()).
		mutable std::atomic<bool> warned_unadmitted_draw_{ false };
#endif
	};
}
