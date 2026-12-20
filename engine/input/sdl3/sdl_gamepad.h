#pragma once

#include "engine/input/gamepad.h"
#include "engine/input/gamepads.h"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_stdinc.h>

#include <array>
#include <span>

namespace labrador
{
	// Pure snapshot of one SDL3 gamepad's state, decoupled from live SDL
	// handles so InputTests can verify axis normalization, button mapping, and
	// slot assignment without a physical controller.
	struct SdlGamepadSnapshot
	{
		bool connected = false;
		Sint16 left_x = 0;
		Sint16 left_y = 0;
		Sint16 right_x = 0;
		Sint16 right_y = 0;
		Sint16 left_trigger = 0;
		Sint16 right_trigger = 0;
		bool south = false;
		bool east = false;
		bool west = false;
		bool north = false;
		bool left_shoulder = false;
		bool right_shoulder = false;
		bool left_stick = false;
		bool right_stick = false;
		bool back = false;
		bool start = false;
		bool dpad_up = false;
		bool dpad_down = false;
		bool dpad_left = false;
		bool dpad_right = false;
	};

	// Converts a supplied SDL3 gamepad snapshot without polling hardware.
	// Disconnected snapshots return a neutral state. Connected snapshots apply
	// no backend deadzone (the game calls apply_deadzone) and preserve SDL3's
	// +y down stick convention.
	GamepadState gamepad_state_from_sdl(const SdlGamepadSnapshot& snapshot);

	// Slot stability table: 0 is SDL3's invalid SDL_JoystickID.
	inline constexpr SDL_JoystickID no_sdl_gamepad = 0;
	using SdlGamepadSlots = std::array<SDL_JoystickID, Gamepads::max_count>;

	// Advances `slots` by one sample given the ascending list of currently
	// connected SDL3 gamepad IDs. Connected pads keep their slots; departed
	// pads free their slots; newly seen pads take the lowest free slot.
	void assign_sdl_gamepad_slots(SdlGamepadSlots& slots,
		std::span<const SDL_JoystickID> present);

	// Normalised [0, 1] motor strength -> SDL_RumbleGamepad [0, 65535].
	Uint16 sdl_rumble_level(float normalized);

	// Duration in seconds -> SDL_RumbleGamepad milliseconds (>= 0).
	Uint32 sdl_rumble_duration_milliseconds(float seconds);
}
