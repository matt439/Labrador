#include "engine/input/gamepad.h"

#include <cmath>
#include <stdexcept>
#include <string>

namespace labrador
{
	bool GamepadState::is_down(GamepadButton button) const
	{
		return (this->buttons & gamepad_button_bit(button)) != 0;
	}

	float GamepadState::trigger(GamepadTrigger trigger) const
	{
		return trigger == GamepadTrigger::left ?
			this->left_trigger : this->right_trigger;
	}

	namespace
	{
		void check_strength(float strength, const char* field)
		{
			if (!std::isfinite(strength) || strength < 0.0f || strength > 1.0f)
			{
				throw std::invalid_argument(std::string("Vibration: ") + field +
					" is " + std::to_string(strength) +
					", not a strength in [0, 1]");
			}
		}
	}

	void check_vibration(const Vibration& vibration)
	{
		check_strength(vibration.low_frequency, "low_frequency");
		check_strength(vibration.high_frequency, "high_frequency");
		if (!std::isfinite(vibration.seconds) || vibration.seconds <= 0.0f ||
			vibration.seconds > max_vibration_seconds)
		{
			throw std::invalid_argument("Vibration: seconds is " +
				std::to_string(vibration.seconds) + ", not in (0, " +
				std::to_string(max_vibration_seconds) + "]");
		}
	}

	bool pressed(const GamepadState& now, const GamepadState& before,
		GamepadButton button)
	{
		// The slot on both frames first, then the edge across them. Without the
		// first half the frame a pad appears on is a press for every button it
		// arrives holding - see gamepad.h for why that is a statement about
		// occupancy and not about identity.
		return now.connected && before.connected &&
			now.is_down(button) && !before.is_down(button);
	}

	bool released(const GamepadState& now, const GamepadState& before,
		GamepadButton button)
	{
		// Symmetrically: a pad that vanishes with a button down did not release
		// it, and a client that wants to hear about that asks for the
		// disconnect. gamepad.h spells the idiom.
		return now.connected && before.connected &&
			!now.is_down(button) && before.is_down(button);
	}

	bool trigger_held(const GamepadState& now, GamepadTrigger trigger,
		float threshold)
	{
		return now.trigger(trigger) > threshold;
	}

	bool trigger_pressed(const GamepadState& now, const GamepadState& before,
		GamepadTrigger trigger, float threshold)
	{
		return now.connected && before.connected &&
			now.trigger(trigger) > threshold &&
			before.trigger(trigger) <= threshold;
	}

	bool trigger_released(const GamepadState& now, const GamepadState& before,
		GamepadTrigger trigger, float threshold)
	{
		return now.connected && before.connected &&
			now.trigger(trigger) <= threshold &&
			before.trigger(trigger) > threshold;
	}

	bool just_connected(const GamepadState& now, const GamepadState& before)
	{
		return now.connected && !before.connected;
	}

	bool just_disconnected(const GamepadState& now, const GamepadState& before)
	{
		return !now.connected && before.connected;
	}

	float apply_deadzone(float value, float deadzone)
	{
		// A deadzone at or past full deflection would leave no live range to
		// rescale into, and a negative one has nothing to cut, so both mean
		// "pass it through" rather than divide by zero.
		if (!(deadzone > 0.0f && deadzone < 1.0f))
		{
			return value;
		}

		const float magnitude = std::fabs(value);
		if (magnitude <= deadzone)
		{
			return 0.0f;
		}

		const float scaled = (magnitude - deadzone) / (1.0f - deadzone);
		return value < 0.0f ? -scaled : scaled;
	}

	Vector2F apply_deadzone(const Vector2F& stick, float deadzone)
	{
		if (!(deadzone > 0.0f && deadzone < 1.0f))
		{
			return stick;
		}

		const float magnitude = stick.length();
		if (magnitude <= deadzone)
		{
			return Vector2F::zero;
		}

		// The direction survives untouched and only the magnitude is rescaled,
		// which is what makes this different from doing the scalar version to
		// each axis.
		const float scaled = (magnitude - deadzone) / (1.0f - deadzone);
		return stick * (scaled / magnitude);
	}

	std::string_view gamepad_button_name(GamepadButton button) noexcept
	{
		switch (button)
		{
		case GamepadButton::a: return "a";
		case GamepadButton::b: return "b";
		case GamepadButton::x: return "x";
		case GamepadButton::y: return "y";
		case GamepadButton::left_shoulder: return "left_shoulder";
		case GamepadButton::right_shoulder: return "right_shoulder";
		case GamepadButton::left_stick: return "left_stick";
		case GamepadButton::right_stick: return "right_stick";
		case GamepadButton::back: return "back";
		case GamepadButton::start: return "start";
		case GamepadButton::dpad_up: return "dpad_up";
		case GamepadButton::dpad_down: return "dpad_down";
		case GamepadButton::dpad_left: return "dpad_left";
		case GamepadButton::dpad_right: return "dpad_right";
		}
		return {};
	}

	std::optional<GamepadButton> gamepad_button_from_name(
		std::string_view name) noexcept
	{
		for (unsigned int index = static_cast<unsigned int>(GamepadButton::a);
			index <= static_cast<unsigned int>(GamepadButton::dpad_right); ++index)
		{
			const GamepadButton button = static_cast<GamepadButton>(index);
			if (gamepad_button_name(button) == name)
			{
				return button;
			}
		}
		return std::nullopt;
	}

	std::string_view gamepad_trigger_name(GamepadTrigger trigger) noexcept
	{
		switch (trigger)
		{
		case GamepadTrigger::left: return "left";
		case GamepadTrigger::right: return "right";
		}
		return {};
	}

	std::optional<GamepadTrigger> gamepad_trigger_from_name(
		std::string_view name) noexcept
	{
		if (name == "left")
		{
			return GamepadTrigger::left;
		}
		if (name == "right")
		{
			return GamepadTrigger::right;
		}
		return std::nullopt;
	}
}
