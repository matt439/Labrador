#pragma once

#include "engine/input/gamepads.h"

namespace components
{
	inline bool any_pad_pressed(const labrador::Gamepads& pads, labrador::GamepadButton button)
	{
		for (int slot = 0; slot < labrador::Gamepads::max_count; ++slot)
		{
			if (pads.pressed(slot, button))
			{
				return true;
			}
		}
		return false;
	}

	inline bool any_pad_held(const labrador::Gamepads& pads, labrador::GamepadButton button)
	{
		for (int slot = 0; slot < labrador::Gamepads::max_count; ++slot)
		{
			if (pads.held(slot, button))
			{
				return true;
			}
		}
		return false;
	}
}
