#pragma once

#include "engine/input/gamepads.h"

#include <algorithm>
#include <array>
#include <span>

namespace labrador::detail
{
	// Keeps each connected pad in the slot it already holds across polls:
	// clears departed occupants first, then assigns newly present ids (skipping
	// `empty_id`) to the lowest free slots. Shared by the SDL3 and Web backends.
	template <typename Id, Id empty_id>
	void assign_stable_gamepad_slots(
		std::array<Id, Gamepads::max_count>& slots,
		std::span<const Id> present)
	{
		for (Id& occupant : slots)
		{
			if (occupant != empty_id &&
				std::find(present.begin(), present.end(), occupant) == present.end())
			{
				occupant = empty_id;
			}
		}

		for (const Id id : present)
		{
			if (id == empty_id)
			{
				continue;
			}
			if (std::find(slots.begin(), slots.end(), id) != slots.end())
			{
				continue;
			}
			const typename std::array<Id, Gamepads::max_count>::iterator free_slot =
				std::find(slots.begin(), slots.end(), empty_id);
			if (free_slot == slots.end())
			{
				break;
			}
			*free_slot = id;
		}
	}
}
