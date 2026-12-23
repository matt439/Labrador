#include "engine/input/gamepad_slots.h"
#include "engine/input/web/standard_gamepad.h"
#include "engine/math/vector2f.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace labrador
{
	namespace
	{
		// The W3C "standard" layout, by index. Buttons 6 and 7 are the
		// triggers, read as analogue values below; 16 is the guide button,
		// which this engine has no name for and which a standard pad may not
		// have, so it is not asked for.
		struct ButtonIndex
		{
			int index;
			GamepadButton button;
		};

		constexpr ButtonIndex standard_buttons[] = {
			{ 0, GamepadButton::a },
			{ 1, GamepadButton::b },
			{ 2, GamepadButton::x },
			{ 3, GamepadButton::y },
			{ 4, GamepadButton::left_shoulder },
			{ 5, GamepadButton::right_shoulder },
			{ 8, GamepadButton::back },
			{ 9, GamepadButton::start },
			{ 10, GamepadButton::left_stick },
			{ 11, GamepadButton::right_stick },
			{ 12, GamepadButton::dpad_up },
			{ 13, GamepadButton::dpad_down },
			{ 14, GamepadButton::dpad_left },
			{ 15, GamepadButton::dpad_right },
		};

		constexpr int standard_button_count = 16;
		constexpr int standard_axis_count = 4;
		constexpr int left_trigger_index = 6;
		constexpr int right_trigger_index = 7;

		float normalize_stick_axis(double raw)
		{
			if (!std::isfinite(raw))
			{
				return 0.0f;
			}
			return std::clamp(static_cast<float>(raw), -1.0f, 1.0f);
		}

		float normalize_trigger_axis(double raw)
		{
			if (!std::isfinite(raw))
			{
				return 0.0f;
			}
			return std::clamp(static_cast<float>(raw), 0.0f, 1.0f);
		}
	}

	bool is_standard_gamepad(const EmscriptenGamepadEvent& pad)
	{
		return std::strcmp(pad.mapping, "standard") == 0 &&
			pad.numButtons >= standard_button_count &&
			pad.numAxes >= standard_axis_count;
	}

	GamepadState gamepad_state_from_standard(const EmscriptenGamepadEvent& pad)
	{
		GamepadState result;
		if (!pad.connected || !is_standard_gamepad(pad))
		{
			return result;
		}

		result.connected = true;
		result.left_stick = Vector2F(
			normalize_stick_axis(pad.axis[0]),
			normalize_stick_axis(pad.axis[1]));
		result.right_stick = Vector2F(
			normalize_stick_axis(pad.axis[2]),
			normalize_stick_axis(pad.axis[3]));

		result.left_trigger =
			normalize_trigger_axis(pad.analogButton[left_trigger_index]);
		result.right_trigger =
			normalize_trigger_axis(pad.analogButton[right_trigger_index]);

		uint16_t buttons = 0;
		for (const ButtonIndex& entry : standard_buttons)
		{
			if (pad.digitalButton[entry.index])
			{
				buttons = static_cast<uint16_t>(buttons |
					gamepad_button_bit(entry.button));
			}
		}
		result.buttons = buttons;

		return result;
	}

	void assign_gamepad_slots(GamepadSlots& slots, std::span<const int> present)
	{
		detail::assign_stable_gamepad_slots<int, no_gamepad>(slots, present);
	}
}
