#include "engine/collision/contacts.h"

#include "engine/collision/broad_phase.h"
#include "engine/collision/collision_object.h"
#include "engine/collision/narrow_phase.h"

#include <optional>
#include <utility>
#include <vector>

namespace labrador
{
	namespace
	{
		// The three filters, cheapest first, for one candidate pair in the
		// exhaustive sweep (mirroring BroadPhase::find_colliding_pairs plus
		// narrow_phase).
		void measure_pair(CollisionObject* a, CollisionObject* b,
			std::vector<Contact>& contacts)
		{
			if (!layers_collide(a->layer(), a->mask(), b->layer(), b->mask()))
			{
				return;
			}

			if (!a->shape()->bounding_boxes_intersect(*b->shape()))
			{
				return;
			}

			const std::optional<Manifold> manifold =
				narrow_phase(*a->shape(), *b->shape());
			if (!manifold.has_value())
			{
				return;
			}

			contacts.push_back(Contact{ a, b,
				manifold->normal, manifold->penetration });
		}
	}

	void find_contacts(std::span<CollisionObject* const> objects,
		std::vector<Contact>& contacts, BroadPhase* broad_phase)
	{
		contacts.clear();
		// Check the whole input before any pair is emitted, including lone
		// objects and those whose masks would otherwise hide broken geometry.
		for (CollisionObject* const object : objects)
		{
			if (object != nullptr && !object->for_deletion())
			{
				object->validate_finite_shape();
			}
		}

		if (broad_phase != nullptr)
		{
			// The grid has already dropped pairs whose layers do not collide
			// or whose bounding boxes cannot overlap, and returns what is left
			// in the same ascending order as the all-pairs sweep below.
			std::vector<std::pair<int, int>>& pairs =
				broad_phase->pairs_buffer();
			broad_phase->find_colliding_pairs(objects, pairs);

			for (const std::pair<int, int>& pair : pairs)
			{
				CollisionObject* const a =
					objects[static_cast<size_t>(pair.first)];
				CollisionObject* const b =
					objects[static_cast<size_t>(pair.second)];
				const std::optional<Manifold> manifold =
					narrow_phase(*a->shape(), *b->shape());
				if (manifold.has_value())
				{
					contacts.push_back(Contact{ a, b,
						manifold->normal, manifold->penetration });
				}
			}
			return;
		}

		for (size_t i = 0; i < objects.size(); i++)
		{
			CollisionObject* const a = objects[i];
			if (a == nullptr || a->for_deletion())
			{
				continue;
			}

			// From i + 1, so every pair is considered once and no object is
			// tested against itself.
			for (size_t j = i + 1; j < objects.size(); j++)
			{
				CollisionObject* const b = objects[j];
				if (b == nullptr || b->for_deletion())
				{
					continue;
				}

				measure_pair(a, b, contacts);
			}
		}
	}

	void dispatch_contacts(std::span<const Contact> contacts)
	{
		for (const Contact& contact : contacts)
		{
			if (contact.a->for_deletion() || contact.b->for_deletion())
			{
				continue;
			}
			contact.a->validate_finite_shape();
			contact.b->validate_finite_shape();

			// Measured again, here, because a response moves things.
			//
			// A player standing on the seam between two floor tiles has two
			// contacts of equal depth. Separating from the first ends the
			// second, and handing over the depth that was true before it
			// would push them out twice - a visible pop at every tile seam.
			// The stored manifold is what the frame looked like before
			// anything responded, which is the right thing for a caller
			// inspecting the list and the wrong thing for the caller acting
			// on it.
			const std::optional<Manifold> manifold =
				narrow_phase(*contact.a->shape(), *contact.b->shape());
			if (!manifold.has_value())
			{
				continue;
			}

			contact.a->on_contact(*contact.b, manifold->normal,
				manifold->penetration);
			// A started pair finishes both halves with the same measurement:
			// the first response may move or retire either participant.
			contact.b->on_contact(*contact.a, -manifold->normal,
				manifold->penetration);
		}
	}
}
