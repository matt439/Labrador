#include "engine/input/sdl3/sdl_gamepad.h"
#include "engine/math/vector2f.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace labrador
{
	namespace
	{
		float normalize_stick_axis(Sint16 raw)
		{
			if (raw < 0)
			{
				return std::clamp(static_cast<float>(raw) / 32768.0f, -1.0f, 1.0f);
			}
			return std::clamp(static_cast<float>(raw) / 32767.0f, -1.0f, 1.0f);
		}

		float normalize_trigger_axis(Sint16 raw)
		{
			if (raw <= 0)
			{
				return 0.0f;
			}
			return std::clamp(static_cast<float>(raw) / 32767.0f, 0.0f, 1.0f);
		}

		uint16_t buttons_of(const SdlGamepadSnapshot& snapshot)
		{
			uint16_t buttons = 0;
			const auto set = [&buttons](bool down, GamepadButton button)
			{
				if (down)
				{
					buttons = static_cast<uint16_t>(buttons |
						gamepad_button_bit(button));
				}
			};

			set(snapshot.south, GamepadButton::a);
			set(snapshot.east, GamepadButton::b);
			set(snapshot.west, GamepadButton::x);
			set(snapshot.north, GamepadButton::y);
			set(snapshot.left_shoulder, GamepadButton::left_shoulder);
			set(snapshot.right_shoulder, GamepadButton::right_shoulder);
			set(snapshot.left_stick, GamepadButton::left_stick);
			set(snapshot.right_stick, GamepadButton::right_stick);
			set(snapshot.back, GamepadButton::back);
			set(snapshot.start, GamepadButton::start);
			set(snapshot.dpad_up, GamepadButton::dpad_up);
			set(snapshot.dpad_down, GamepadButton::dpad_down);
			set(snapshot.dpad_left, GamepadButton::dpad_left);
			set(snapshot.dpad_right, GamepadButton::dpad_right);

			return buttons;
		}
	}

	GamepadState gamepad_state_from_sdl(const SdlGamepadSnapshot& snapshot)
	{
		GamepadState result;
		if (!snapshot.connected)
		{
			return result;
		}

		result.connected = true;
		result.left_stick = Vector2F(
			normalize_stick_axis(snapshot.left_x),
			normalize_stick_axis(snapshot.left_y));
		result.right_stick = Vector2F(
			normalize_stick_axis(snapshot.right_x),
			normalize_stick_axis(snapshot.right_y));
		result.left_trigger = normalize_trigger_axis(snapshot.left_trigger);
		result.right_trigger = normalize_trigger_axis(snapshot.right_trigger);
		result.buttons = buttons_of(snapshot);

		return result;
	}

	void assign_sdl_gamepad_slots(SdlGamepadSlots& slots,
		std::span<const SDL_JoystickID> present)
	{
		for (SDL_JoystickID& occupant : slots)
		{
			if (occupant != no_sdl_gamepad &&
				std::find(present.begin(), present.end(), occupant) == present.end())
			{
				occupant = no_sdl_gamepad;
			}
		}

		for (const SDL_JoystickID id : present)
		{
			if (id == no_sdl_gamepad)
			{
				continue;
			}
			if (std::find(slots.begin(), slots.end(), id) != slots.end())
			{
				continue;
			}
			const SdlGamepadSlots::iterator free_slot =
				std::find(slots.begin(), slots.end(), no_sdl_gamepad);
			if (free_slot == slots.end())
			{
				break;
			}
			*free_slot = id;
		}
	}

	Uint16 sdl_rumble_level(float normalized)
	{
		if (!std::isfinite(normalized))
		{
			return 0;
		}
		const float clamped = std::clamp(normalized, 0.0f, 1.0f);
		return static_cast<Uint16>(std::lround(clamped * 65535.0f));
	}

	Uint32 sdl_rumble_duration_milliseconds(float seconds)
	{
		if (!std::isfinite(seconds) || seconds <= 0.0f)
		{
			return 0;
		}
		const float clamped = std::min(seconds, max_vibration_seconds);
		return std::max<Uint32>(1u,
			static_cast<Uint32>(std::lround(clamped * 1000.0f)));
	}
}
