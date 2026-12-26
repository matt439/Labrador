#include <doctest/doctest.h>

#include "engine/scene/scene.h"
#include "engine/core/diagnostic.h"
#include "engine/math/rectanglef.h"
#include "engine/math/vector2f.h"
#include "engine/render/renderer.h"
#include "tests/collision/stub_collider.h"

#include <functional>
#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

using labrador::CollisionLayer;
using labrador::CollisionObject;
using labrador::GameObject;
using labrador::Scene;
using labrador::Camera;
using labrador::RectangleF;
using labrador::Vector2F;
using labrador::Viewport;

namespace
{
	constexpr CollisionLayer player_layer = 1u << 0;
	constexpr CollisionLayer wall_layer = 1u << 1;

	using ContactPair = std::pair<labrador::CollisionTag, labrador::CollisionTag>;

	class ContactLifetimeCollider final : public StubCollider
	{
	public:
		using Response = std::function<void(CollisionObject&)>;

		ContactLifetimeCollider(labrador::CollisionTag tag,
			std::vector<ContactPair>* calls,
			std::vector<labrador::CollisionTag>* destroyed) :
			StubCollider(RectangleF(0.0f, 0.0f, 10.0f, 10.0f), 1u, 1u, tag),
			calls_(calls), destroyed_(destroyed)
		{
		}

		~ContactLifetimeCollider() override
		{
			this->destroyed_->push_back(this->tag());
		}

		ContactLifetimeCollider(const ContactLifetimeCollider&) = delete;
		ContactLifetimeCollider& operator=(const ContactLifetimeCollider&) = delete;

		void on_contact(CollisionObject& other,
			const Vector2F&, float) override
		{
			CHECK(this->destroyed_->empty());
			this->calls_->emplace_back(this->tag(), other.tag());
			if (this->response_)
			{
				this->response_(other);
			}
		}

		void set_response(Response response) { this->response_ = std::move(response); }

	private:
		std::vector<ContactPair>* calls_;
		std::vector<labrador::CollisionTag>* destroyed_;
		Response response_;
	};

	// Counts the ticks it was stepped for, which is all the scene does to a
	// plain object.
	class TestObject : public GameObject
	{
	public:
		explicit TestObject(const RectangleF& rectangle) :
			rectangle_(rectangle)
		{
		}

		void update(float dt) override
		{
			this->updates_++;
			this->last_dt_ = dt;
		}

		void draw(labrador::DrawList& /*draw_list*/) const override {}
		RectangleF bounds() const override { return this->rectangle_; }

		int updates() const { return this->updates_; }
		float last_dt() const { return this->last_dt_; }

	private:
		RectangleF rectangle_;
		int updates_ = 0;
		float last_dt_ = 0.0f;
	};

	// The shared stub, counting its updates and contacts, and able to refuse
	// deletion the way level geometry does.
	class TestCollider final : public StubCollider
	{
	public:
		using StubCollider::StubCollider;

		void update(float /*dt*/) override { this->updates_++; }

		void set_for_deletion(bool for_deletion) override
		{
			if (this->fixed_)
			{
				return;
			}
			this->StubCollider::set_for_deletion(for_deletion);
		}

		void on_contact(CollisionObject& other,
			const Vector2F& /*normal*/, float /*penetration*/) override
		{
			this->contacts_++;
			this->last_other_ = &other;
		}

		int updates() const { return this->updates_; }
		int contacts() const { return this->contacts_; }
		const CollisionObject* last_other() const { return this->last_other_; }

		// Level geometry: it cannot be removed and ignores the request, which is
		// the default CollisionObject::set_for_deletion documents.
		void make_fixed() { this->fixed_ = true; }

	private:
		bool fixed_ = false;
		int updates_ = 0;
		int contacts_ = 0;
		const CollisionObject* last_other_ = nullptr;
	};

	// Logs its id every update and counts its own destruction, so a test can
	// see both what the scene still steps, in what order, and what it freed.
	class LoggingObject : public GameObject
	{
	public:
		LoggingObject(int id, std::vector<int>* log, int* destroyed) :
			id_(id), log_(log), destroyed_(destroyed)
		{
		}
		~LoggingObject() override { ++*this->destroyed_; }

		LoggingObject(const LoggingObject&) = delete;
		LoggingObject& operator=(const LoggingObject&) = delete;

		void update(float /*dt*/) override { this->log_->push_back(this->id_); }
		void draw(labrador::DrawList& /*draw_list*/) const override {}
		RectangleF bounds() const override { return RectangleF(); }

	private:
		int id_ = 0;
		std::vector<int>* log_ = nullptr;
		int* destroyed_ = nullptr;
	};

	// The collision counterpart: logs its id every update, into the same log
	// a LoggingObject writes, so one list shows the order across both kinds.
	class LoggingCollider final : public StubCollider
	{
	public:
		LoggingCollider(int id, std::vector<int>* log) :
			StubCollider(RectangleF(0.0f, 0.0f, 4.0f, 4.0f), player_layer,
				wall_layer),
			id_(id), log_(log)
		{
		}

		void update(float /*dt*/) override { this->log_->push_back(this->id_); }

	private:
		int id_ = 0;
		std::vector<int>* log_ = nullptr;
	};

	// Adds one object of each kind from inside its first update(), the call
	// add() is deferred for, and logs its own id like the rest.
	class SpawningObject : public GameObject
	{
	public:
		SpawningObject(int id, Scene* scene, std::vector<int>* log,
			int* destroyed) :
			id_(id), scene_(scene), log_(log), destroyed_(destroyed)
		{
		}

		void update(float /*dt*/) override
		{
			this->log_->push_back(this->id_);
			if (this->spawned_)
			{
				return;
			}
			this->spawned_ = true;
			this->scene_->add(std::make_unique<LoggingObject>(this->id_ + 1,
				this->log_, this->destroyed_));
			this->scene_->add(std::make_unique<LoggingCollider>(this->id_ + 2,
				this->log_));
		}
		void draw(labrador::DrawList& /*draw_list*/) const override {}
		RectangleF bounds() const override { return RectangleF(); }

	private:
		int id_ = 0;
		Scene* scene_ = nullptr;
		std::vector<int>* log_ = nullptr;
		int* destroyed_ = nullptr;
		bool spawned_ = false;
	};

	// Asks to be removed from inside its own update(), the call remove() is
	// deferred for.
	class SelfRemovingObject : public GameObject
	{
	public:
		explicit SelfRemovingObject(Scene* scene) : scene_(scene) {}

		void update(float /*dt*/) override
		{
			this->updates_++;
			this->scene_->remove(this);
		}
		void draw(labrador::DrawList& /*draw_list*/) const override {}
		RectangleF bounds() const override { return RectangleF(); }

		int updates() const { return this->updates_; }

	private:
		Scene* scene_ = nullptr;
		int updates_ = 0;
	};

	// No thread pool and no partitioner. Everything below the draw is
	// single-threaded anyway, and draw() itself needs a Renderer, so
	// Scene::draw is covered by fanout_tests.cpp, cull_tests.cpp and
	// order_tests.cpp. tests/scene/CMakeLists.txt adds those sources only with
	// the null renderer, whose recording needs no window or graphics adapter.
	Scene make_scene() { return Scene(nullptr, nullptr); }

	bool holds(const Scene& scene, const CollisionObject* object)
	{
		for (const CollisionObject* candidate : scene.collision_objects())
		{
			if (candidate == object)
			{
				return true;
			}
		}
		return false;
	}
}

TEST_CASE("add() returns the object's own type, and defers the insertion")
{
	Scene scene = make_scene();

	TestCollider* collider = scene.add(std::make_unique<TestCollider>(
		RectangleF(0.0f, 0.0f, 10.0f, 10.0f), player_layer, wall_layer));

	// A pointer of the derived type, valid the moment add() returns - which is
	// what a caller that has to keep speaking to the object needs.
	REQUIRE(collider != nullptr);
	CHECK(collider->bounds().width == doctest::Approx(10.0f));

	// And not in the world yet.
	CHECK(scene.collision_objects().empty());

	scene.end_tick();

	CHECK(scene.collision_objects().size() == 1);
	CHECK(holds(scene, collider));
}

TEST_CASE("update() steps every object in the world, and nothing pending")
{
	Scene scene = make_scene();

	TestObject* plain = scene.add(std::make_unique<TestObject>(
		RectangleF(0.0f, 0.0f, 4.0f, 4.0f)));
	TestCollider* collider = scene.add(std::make_unique<TestCollider>(
		RectangleF(0.0f, 0.0f, 4.0f, 4.0f), player_layer, wall_layer));

	// Nothing has been admitted, so nothing steps.
	scene.update(0.5f);
	CHECK(plain->updates() == 0);
	CHECK(collider->updates() == 0);

	scene.end_tick();

	scene.update(0.25f);
	CHECK(plain->updates() == 1);
	CHECK(plain->last_dt() == doctest::Approx(0.25f));
	CHECK(collider->updates() == 1);
}

TEST_CASE("CONTRACT: update() steps collision objects in insertion order, then plain objects")
{
	// Before the scene, so they outlive the objects that write to them.
	std::vector<int> log;
	int destroyed = 0;
	Scene scene = make_scene();

	// Interleaved on purpose: the split is by kind, not by when. Collision
	// ids are in the twenties.
	scene.add(std::make_unique<LoggingObject>(1, &log, &destroyed));
	scene.add(std::make_unique<LoggingCollider>(21, &log));
	scene.add(std::make_unique<LoggingObject>(2, &log, &destroyed));
	scene.add(std::make_unique<LoggingCollider>(22, &log));
	scene.add(std::make_unique<LoggingObject>(3, &log, &destroyed));
	scene.add(std::make_unique<LoggingCollider>(23, &log));
	scene.end_tick();

	scene.update(0.0f);
	CHECK(log == std::vector<int>{ 21, 22, 23, 1, 2, 3 });

	// The same order every tick.
	log.clear();
	scene.end_tick();
	scene.update(0.0f);
	CHECK(log == std::vector<int>{ 21, 22, 23, 1, 2, 3 });
}

TEST_CASE("CONTRACT: a removal or a retirement keeps update order, and a later add steps last of its kind")
{
	// Before the scene, so they outlive the objects that write to them.
	std::vector<int> log;
	int destroyed = 0;
	Scene scene = make_scene();

	LoggingObject* first_plain =
		scene.add(std::make_unique<LoggingObject>(1, &log, &destroyed));
	scene.add(std::make_unique<LoggingObject>(2, &log, &destroyed));
	scene.add(std::make_unique<LoggingObject>(3, &log, &destroyed));
	scene.add(std::make_unique<LoggingCollider>(21, &log));
	LoggingCollider* removed_collider =
		scene.add(std::make_unique<LoggingCollider>(22, &log));
	LoggingCollider* retired_collider =
		scene.add(std::make_unique<LoggingCollider>(23, &log));
	scene.add(std::make_unique<LoggingCollider>(24, &log));
	scene.add(std::make_unique<LoggingCollider>(25, &log));
	scene.end_tick();

	// Both ways out, from the front and the middle of a list, with adds of
	// both kinds waiting in the same tick.
	scene.remove(first_plain);
	scene.remove(removed_collider);
	retired_collider->set_for_deletion(true);
	scene.add(std::make_unique<LoggingCollider>(26, &log));
	scene.add(std::make_unique<LoggingObject>(4, &log, &destroyed));

	// Asked for is not gone, and added is not admitted: this tick still
	// steps the world the last end_tick() left.
	scene.update(0.0f);
	CHECK(log == std::vector<int>{ 21, 22, 23, 24, 25, 1, 2, 3 });

	scene.end_tick();
	CHECK(destroyed == 1);

	log.clear();
	scene.update(0.0f);
	CHECK(log == std::vector<int>{ 21, 24, 25, 26, 2, 3, 4 });
}

TEST_CASE("CONTRACT: an object added from inside update() first steps next tick, last of its kind")
{
	// Before the scene, so they outlive the objects that write to them.
	std::vector<int> log;
	int destroyed = 0;
	Scene scene = make_scene();

	// The spawner is the first plain object, with one of each kind after
	// it, so an add that joined the walk in progress would show in the log.
	scene.add(std::make_unique<SpawningObject>(10, &scene, &log, &destroyed));
	scene.add(std::make_unique<LoggingObject>(1, &log, &destroyed));
	scene.add(std::make_unique<LoggingCollider>(21, &log));
	scene.end_tick();

	// It adds plain object 11 and collision object 12 here.
	scene.update(0.0f);
	CHECK(log == std::vector<int>{ 21, 10, 1 });

	scene.end_tick();

	log.clear();
	scene.update(0.0f);
	CHECK(log == std::vector<int>{ 21, 12, 10, 1, 11 });
}

TEST_CASE("resolve() measures the pairs in the world and tells both sides")
{
	Scene scene = make_scene();

	TestCollider* player = scene.add(std::make_unique<TestCollider>(
		RectangleF(0.0f, 0.0f, 10.0f, 10.0f), player_layer, wall_layer));
	TestCollider* wall = scene.add(std::make_unique<TestCollider>(
		RectangleF(8.0f, 0.0f, 10.0f, 10.0f), wall_layer, player_layer));
	scene.end_tick();

	scene.resolve();

	REQUIRE(scene.contacts().size() == 1);
	CHECK(player->contacts() == 1);
	CHECK(wall->contacts() == 1);
	CHECK(player->last_other() == wall);
	CHECK(wall->last_other() == player);
}

TEST_CASE("an object added mid-tick is swept by the next tick, not this one")
{
	// This is what the deferral is for, and it is not tidiness: the players and
	// their projectiles are one list, so a push from inside the loop walking it
	// would invalidate the walk.
	Scene scene = make_scene();

	TestCollider* wall = scene.add(std::make_unique<TestCollider>(
		RectangleF(0.0f, 0.0f, 10.0f, 10.0f), wall_layer, player_layer));
	scene.end_tick();

	// A weapon fires, on top of the wall.
	TestCollider* bullet = scene.add(std::make_unique<TestCollider>(
		RectangleF(2.0f, 2.0f, 2.0f, 2.0f), player_layer, wall_layer));

	scene.resolve();
	CHECK(scene.contacts().empty());
	CHECK(wall->contacts() == 0);
	CHECK(bullet->contacts() == 0);

	scene.end_tick();
	scene.resolve();

	CHECK(scene.contacts().size() == 1);
	CHECK(bullet->contacts() == 1);
}

TEST_CASE("end_tick() retires before it admits")
{
	Scene scene = make_scene();

	TestCollider* doomed = scene.add(std::make_unique<TestCollider>(
		RectangleF(0.0f, 0.0f, 10.0f, 10.0f), player_layer, wall_layer));
	scene.end_tick();
	REQUIRE(scene.collision_objects().size() == 1);

	doomed->set_for_deletion(true);
	TestCollider* fresh = scene.add(std::make_unique<TestCollider>(
		RectangleF(100.0f, 100.0f, 10.0f, 10.0f), player_layer, wall_layer));

	scene.end_tick();

	// The new object cannot have been caught by the retirement pass that ran
	// before it existed, and the flagged one is gone.
	REQUIRE(scene.collision_objects().size() == 1);
	CHECK(holds(scene, fresh));
}

TEST_CASE("the world's bounds retire what leaves them")
{
	Scene scene = make_scene();
	scene.set_bounds(RectangleF(0.0f, 0.0f, 100.0f, 100.0f));

	TestCollider* inside = scene.add(std::make_unique<TestCollider>(
		RectangleF(10.0f, 10.0f, 5.0f, 5.0f), player_layer, wall_layer));
	TestCollider* outside = scene.add(std::make_unique<TestCollider>(
		RectangleF(500.0f, 500.0f, 5.0f, 5.0f), player_layer, wall_layer));

	// The pending pass admits both, and the retirement pass ran before them, so
	// the one out of bounds survives its first end_tick and dies on its second.
	scene.end_tick();
	CHECK(scene.collision_objects().size() == 2);

	scene.end_tick();

	REQUIRE(scene.collision_objects().size() == 1);
	CHECK(holds(scene, inside));
	CHECK(!holds(scene, outside));
}

TEST_CASE("bounds are optional, and an object that refuses removal keeps it")
{
	Scene unbounded = make_scene();
	TestCollider* far_away = unbounded.add(std::make_unique<TestCollider>(
		RectangleF(-9000.0f, -9000.0f, 5.0f, 5.0f), player_layer, wall_layer));
	unbounded.end_tick();
	unbounded.end_tick();

	CHECK(!unbounded.bounds().has_value());
	CHECK(unbounded.in_bounds(*far_away));
	CHECK(unbounded.collision_objects().size() == 1);

	// Fixed geometry outside the bounds: the scene asks, the object declines,
	// and nothing is silently deleted out from under the level.
	Scene bounded = make_scene();
	bounded.set_bounds(RectangleF(0.0f, 0.0f, 100.0f, 100.0f));
	TestCollider* fixed = bounded.add(std::make_unique<TestCollider>(
		RectangleF(500.0f, 500.0f, 5.0f, 5.0f), wall_layer, player_layer));
	fixed->make_fixed();
	bounded.end_tick();
	bounded.end_tick();

	CHECK(!bounded.in_bounds(*fixed));
	CHECK(bounded.collision_objects().size() == 1);
}

TEST_CASE("the view list is the game's, and it is refilled not appended to")
{
	Scene scene = make_scene();

	CHECK(scene.view_count() == 0);

	scene.add_view(Viewport(0.0f, 0.0f, 640.0f, 360.0f),
		Camera(Vector2F(100.0f, 50.0f), 2.0f));
	scene.add_view(Viewport(640.0f, 0.0f, 640.0f, 360.0f));

	REQUIRE(scene.view_count() == 2);
	CHECK(scene.view(0).viewport.width == doctest::Approx(640.0f));
	CHECK(scene.view(0).camera.scale == doctest::Approx(2.0f));

	// The default is the identity, so a caller that only ever wanted screen
	// space never mentions a camera.
	CHECK(scene.view(1).camera == Camera::default_camera);

	CHECK_THROWS_AS(scene.view(2), std::out_of_range);
	CHECK_THROWS_AS(scene.view(-1), std::out_of_range);

	scene.clear_views();
	CHECK(scene.view_count() == 0);
}

TEST_CASE("end_tick expires contacts whether or not their participants retire")
{
	Scene scene = make_scene();
	TestCollider* player = scene.add(std::make_unique<TestCollider>(
		RectangleF(0.0f, 0.0f, 10.0f, 10.0f), player_layer, wall_layer));
	scene.add(std::make_unique<TestCollider>(
		RectangleF(8.0f, 0.0f, 10.0f, 10.0f), wall_layer, player_layer));
	scene.end_tick();
	scene.resolve();
	REQUIRE(scene.contacts().size() == 1);

	SUBCASE("surviving pairs are measured afresh on the next resolve")
	{
		scene.end_tick();
		CHECK(scene.contacts().empty());
		scene.resolve();
		CHECK(scene.contacts().size() == 1);
	}
	SUBCASE("retired participants never remain in a fresh contacts span")
	{
		player->set_for_deletion(true);
		scene.end_tick();
		CHECK(scene.collision_objects().size() == 1);
		CHECK(scene.contacts().empty());
		scene.resolve();
		CHECK(scene.contacts().empty());
	}
}

TEST_CASE("mutable counterpart retirement preserves both halves and defers destruction")
{
	for (bool retire : { false, true })
	{
		CAPTURE(retire);
		std::vector<ContactPair> calls;
		std::vector<labrador::CollisionTag> destroyed;
		Scene scene(nullptr, nullptr);
		ContactLifetimeCollider* a = scene.add(std::make_unique<ContactLifetimeCollider>(
			30, &calls, &destroyed));
		ContactLifetimeCollider* b = scene.add(std::make_unique<ContactLifetimeCollider>(
			10, &calls, &destroyed));
		scene.add(std::make_unique<ContactLifetimeCollider>(20, &calls, &destroyed));
		a->set_response([&scene, retire](CollisionObject& other)
			{
				if (other.tag() == 10u)
				{
					if (retire)
					{
						other.set_for_deletion(true);
					}
					scene.remove(&other);
				}
			});
		scene.end_tick();
		scene.resolve();
		const std::vector<ContactPair> expected = retire ?
			std::vector<ContactPair>{ { 30, 10 }, { 10, 30 }, { 30, 20 }, { 20, 30 } } :
			std::vector<ContactPair>{ { 30, 10 }, { 10, 30 }, { 30, 20 }, { 20, 30 },
				{ 10, 20 }, { 20, 10 } };
		CHECK(calls == expected);
		REQUIRE(destroyed.empty());
		CHECK(b->tag() == 10u); // Still a live borrowed participant after its response.
		CHECK(b->for_deletion() == retire);
		CHECK(scene.contacts().size() == 3); // Includes a skipped pair when retired.
		CHECK(scene.collision_objects().size() == 3);

		// Pending additions append after surviving registrations. Removal does
		// not reorder the survivors, even though the tag values are unsorted.
		scene.add(std::make_unique<ContactLifetimeCollider>(5, &calls, &destroyed));
		scene.end_tick();
		const std::vector<labrador::CollisionTag> expected_destroyed{ 10 };
		CHECK(destroyed == expected_destroyed);
		CHECK(scene.contacts().empty());
		const std::span<CollisionObject* const> survivors = scene.collision_objects();
		REQUIRE(survivors.size() == 3);
		CHECK(survivors[0]->tag() == 30u);
		CHECK(survivors[1]->tag() == 20u);
		CHECK(survivors[2]->tag() == 5u);
		calls.clear();
		// Subsequent callbacks must not confuse last tick's completed removal
		// with destruction during this dispatch.
		destroyed.clear();
		scene.resolve();
		const std::vector<ContactPair> next_expected{
			{ 30, 20 }, { 20, 30 }, { 30, 5 }, { 5, 30 }, { 20, 5 }, { 5, 20 } };
		CHECK(calls == next_expected);
	}
}

TEST_CASE("remove() takes a plain object out at end_tick, and the rest keep their order")
{
	// Before the scene, so they outlive the objects that write to them.
	std::vector<int> log;
	int destroyed = 0;
	Scene scene = make_scene();

	scene.add(std::make_unique<LoggingObject>(1, &log, &destroyed));
	LoggingObject* middle =
		scene.add(std::make_unique<LoggingObject>(2, &log, &destroyed));
	scene.add(std::make_unique<LoggingObject>(3, &log, &destroyed));
	scene.end_tick();

	// Until the tick ends it is still in the world.
	scene.remove(middle);
	scene.update(0.0f);
	CHECK(log == std::vector<int>{ 1, 2, 3 });
	CHECK(destroyed == 0);

	scene.end_tick();
	CHECK(destroyed == 1);

	log.clear();
	scene.update(0.0f);
	CHECK(log == std::vector<int>{ 1, 3 });
}

TEST_CASE("remove() takes a collision object out whatever it says about deletion")
{
	Scene scene = make_scene();

	// Fixed geometry ignores set_for_deletion, so neither the sweep nor a
	// flag retires it. remove() is the game saying so itself.
	TestCollider* wall = scene.add(std::make_unique<TestCollider>(
		RectangleF(0.0f, 0.0f, 10.0f, 10.0f), wall_layer, player_layer));
	wall->make_fixed();
	TestCollider* other = scene.add(std::make_unique<TestCollider>(
		RectangleF(50.0f, 0.0f, 10.0f, 10.0f), wall_layer, player_layer));
	scene.end_tick();
	REQUIRE(scene.collision_objects().size() == 2);

	scene.remove(wall);
	CHECK(scene.collision_objects().size() == 2);

	scene.end_tick();
	REQUIRE(scene.collision_objects().size() == 1);
	CHECK(holds(scene, other));
}

TEST_CASE("an object added and removed in the same tick is never admitted")
{
	// Before the scene, so they outlive the objects that write to them.
	std::vector<int> log;
	int destroyed = 0;
	Scene scene = make_scene();

	LoggingObject* brief =
		scene.add(std::make_unique<LoggingObject>(1, &log, &destroyed));
	TestCollider* brief_collider = scene.add(std::make_unique<TestCollider>(
		RectangleF(0.0f, 0.0f, 10.0f, 10.0f), player_layer, wall_layer));
	scene.remove(brief);
	scene.remove(brief_collider);
	scene.end_tick();

	CHECK(destroyed == 1);
	CHECK(scene.collision_objects().empty());
	scene.update(0.0f);
	CHECK(log.empty());
}

TEST_CASE("an object may remove itself from inside its own update")
{
	Scene scene = make_scene();
	SelfRemovingObject* object =
		scene.add(std::make_unique<SelfRemovingObject>(&scene));
	scene.end_tick();

	scene.update(0.0f);
	CHECK(object->updates() == 1);
	scene.end_tick();

	// Gone: a second update steps nothing, and the pointer is no longer the
	// scene's to be asked about.
	scene.update(0.0f);
	CHECK_THROWS_AS(scene.remove(object), std::invalid_argument);
}

TEST_CASE("asking twice is asking once, and a pointer the scene does not hold throws")
{
	// Before the scene, so they outlive the objects that write to them.
	std::vector<int> log;
	int destroyed = 0;
	Scene scene = make_scene();

	LoggingObject* object =
		scene.add(std::make_unique<LoggingObject>(1, &log, &destroyed));
	scene.end_tick();

	scene.remove(object);
	scene.remove(object);
	scene.end_tick();
	CHECK(destroyed == 1);

	CHECK_THROWS_AS(scene.remove(nullptr), std::invalid_argument);
	CHECK_THROWS_AS(scene.remove(object), std::invalid_argument);

	Scene elsewhere = make_scene();
	LoggingObject* foreign =
		elsewhere.add(std::make_unique<LoggingObject>(2, &log, &destroyed));
	CHECK_THROWS_AS(scene.remove(foreign), std::invalid_argument);
}

TEST_CASE("default-constructed Scene works single-threaded and removes pending objects")
{
	std::vector<int> log;
	int destroyed = 0;
	Scene scene;

	LoggingObject* pending =
		scene.add(std::make_unique<LoggingObject>(7, &log, &destroyed));
	scene.remove(pending);
	scene.end_tick();
	CHECK(destroyed == 1);
	CHECK_THROWS_AS(scene.remove(pending), std::invalid_argument);
}

TEST_CASE("Scene forwards segment_cast, raycast and query_region over live colliders")
{
	Scene scene;
	StubCollider* wall = scene.add(std::make_unique<StubCollider>(
		RectangleF(30.0f, 0.0f, 10.0f, 20.0f), wall_layer, player_layer, 1));
	StubCollider* player = scene.add(std::make_unique<StubCollider>(
		RectangleF(10.0f, 0.0f, 10.0f, 20.0f), player_layer, wall_layer, 2));

	// Pending objects are not yet in the world until end_tick().
	CHECK_FALSE(scene.segment_cast(Vector2F(0.0f, 10.0f), Vector2F(50.0f, 10.0f)).has_value());

	scene.end_tick();

	const std::optional<labrador::RayHit> hit =
		scene.segment_cast(Vector2F(0.0f, 10.0f), Vector2F(50.0f, 10.0f));
	REQUIRE(hit.has_value());
	CHECK(hit->object == player);

	const std::optional<labrador::RayHit> wall_hit =
		scene.raycast(Vector2F(0.0f, 10.0f), Vector2F(1.0f, 0.0f), 50.0f, wall_layer);
	REQUIRE(wall_hit.has_value());
	CHECK(wall_hit->object == wall);

	std::vector<CollisionObject*> overlapping;
	scene.query_region(RectangleF(0.0f, 0.0f, 50.0f, 20.0f), overlapping);
	REQUIRE(overlapping.size() == 2);
	CHECK(overlapping[0] == wall);
	CHECK(overlapping[1] == player);

	scene.remove(player);
	scene.end_tick();
	scene.query_region(RectangleF(0.0f, 0.0f, 50.0f, 20.0f), overlapping);
	REQUIRE(overlapping.size() == 1);
	CHECK(overlapping[0] == wall);
}

TEST_CASE("Scene::add rejects null objects and set_bounds rejects non-finite bounds")
{
	Scene scene = make_scene();
	std::unique_ptr<GameObject> empty_object;
	std::unique_ptr<CollisionObject> empty_collider;
	CHECK_THROWS_AS(scene.add(std::move(empty_object)), std::invalid_argument);
	CHECK_THROWS_AS(scene.add(std::move(empty_collider)), std::invalid_argument);
	scene.end_tick();

	const float nan = std::numeric_limits<float>::quiet_NaN();
	CHECK_THROWS_AS(scene.set_bounds(RectangleF(nan, 0.0f, 10.0f, 10.0f)),
		std::invalid_argument);
	CHECK_THROWS_AS(scene.set_bounds(RectangleF(0.0f, 0.0f, nan, 10.0f)),
		std::invalid_argument);
}

TEST_CASE("Scene::end_tick defers destructors until scene invariants are restored")
{
	Scene scene = make_scene();
	struct ReentrantObject : GameObject
	{
		Scene* scene = nullptr;
		const GameObject* peer = nullptr;
		bool* ran = nullptr;
		ReentrantObject(Scene* s, const GameObject* p, bool* r)
			: scene(s), peer(p), ran(r) {}
		~ReentrantObject() override
		{
			if (this->scene != nullptr && this->peer != nullptr)
			{
				this->scene->remove(this->peer);
				this->scene->add(std::make_unique<TestObject>(
					RectangleF(5.0f, 5.0f, 2.0f, 2.0f)));
				*this->ran = true;
			}
		}
		void update(float /*dt*/) override {}
		void draw(labrador::DrawList& /*list*/) const override {}
		RectangleF bounds() const override { return RectangleF(0.0f, 0.0f, 1.0f, 1.0f); }
	};

	bool ran = false;
	TestCollider* peer = scene.add(std::make_unique<TestCollider>(
		RectangleF(1.0f, 1.0f, 2.0f, 2.0f), player_layer, wall_layer));
	ReentrantObject* first = scene.add(
		std::make_unique<ReentrantObject>(&scene, peer, &ran));
	scene.end_tick();

	scene.remove(first);
	scene.end_tick();
	CHECK(ran);

	// The peer removal and the replacement add queued from ~ReentrantObject
	// take effect on the next end_tick() cleanly.
	scene.end_tick();
	CHECK_FALSE(holds(scene, peer));
}

#ifndef NDEBUG
TEST_CASE("Scene::draw warns once in Debug when pending objects exist with none admitted")
{
	struct Capture
	{
		std::vector<std::string> messages;
		static void on_message(std::string_view message, void* context) noexcept
		{
			try
			{
				static_cast<Capture*>(context)->messages.emplace_back(message);
			}
			catch (...)
			{
			}
		}
	};

	Capture capture;
	labrador::set_diagnostic_callback(&Capture::on_message, &capture);

	Scene scene;
	scene.add(std::make_unique<TestObject>(RectangleF(0.0f, 0.0f, 10.0f, 10.0f)));

	labrador::Renderer renderer;
	scene.draw(renderer);
	scene.draw(renderer);

	labrador::set_diagnostic_callback(nullptr, nullptr);
	CHECK(capture.messages.size() == 1u);
	CHECK(capture.messages[0].find("end_tick()") != std::string::npos);

	scene.end_tick();
	capture.messages.clear();
	labrador::set_diagnostic_callback(&Capture::on_message, &capture);
	scene.draw(renderer);
	labrador::set_diagnostic_callback(nullptr, nullptr);
	CHECK(capture.messages.empty());
}
#endif

TEST_CASE("Scene::resolve and Scene::end_tick throw on reentrancy during contact dispatch")
{
	Scene scene(nullptr, nullptr);
	std::vector<ContactPair> calls;
	std::vector<labrador::CollisionTag> destroyed;
	ContactLifetimeCollider* a = scene.add(std::make_unique<ContactLifetimeCollider>(
		1, &calls, &destroyed));
	scene.add(std::make_unique<ContactLifetimeCollider>(2, &calls, &destroyed));
	bool caught_resolve = false;
	bool caught_end_tick = false;
	a->set_response([&](CollisionObject&)
	{
		try
		{
			scene.resolve();
		}
		catch (const std::logic_error&)
		{
			caught_resolve = true;
		}
		try
		{
			scene.end_tick();
		}
		catch (const std::logic_error&)
		{
			caught_end_tick = true;
		}
	});
	scene.end_tick();
	scene.resolve();
	CHECK(caught_resolve);
	CHECK(caught_end_tick);
}
