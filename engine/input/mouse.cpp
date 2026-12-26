#include "engine/input/mouse.h"

#include <cmath>

namespace labrador
{
	namespace
	{
		// MouseButton::none and MouseButton::count are bounds rather than
		// buttons, and everything below funnels through here so neither can
		// index the mask.
		bool is_button(MouseButton button)
		{
			const unsigned int index = static_cast<unsigned int>(button);
			return index > static_cast<unsigned int>(MouseButton::none) &&
				index < static_cast<unsigned int>(MouseButton::count);
		}

		uint8_t bit_of(MouseButton button)
		{
			return static_cast<uint8_t>(
				1u << static_cast<unsigned int>(button));
		}
	}

	bool MouseState::is_down(MouseButton button) const
	{
		if (!is_button(button))
		{
			return false;
		}
		return (this->buttons & bit_of(button)) != 0;
	}

	bool pressed(const MouseState& now, const MouseState& before,
		MouseButton button)
	{
		if (!is_button(button) || !now.focused || !before.focused ||
			now.button_epoch != before.button_epoch)
		{
			return false;
		}
		return (now.pressed_buttons & bit_of(button)) != 0 ||
			(now.is_down(button) && !before.is_down(button));
	}

	bool released(const MouseState& now, const MouseState& before,
		MouseButton button)
	{
		if (!is_button(button) || !now.focused || !before.focused ||
			now.button_epoch != before.button_epoch)
		{
			return false;
		}
		return (now.released_buttons & bit_of(button)) != 0 ||
			(!now.is_down(button) && before.is_down(button));
	}

	Vector2I motion(const MouseState& now, const MouseState& before)
	{
		// The cursor is wherever the desktop left it when focus returns, so
		// the difference across an unfocused frame is not motion - it is the
		// distance between two unrelated places.
		if (!now.focused || !before.focused ||
			now.focus_epoch != before.focus_epoch)
		{
			return Vector2I::zero;
		}
		return now.position - before.position;
	}

	bool just_focused(const MouseState& now, const MouseState& before)
	{
		return now.focused && !before.focused;
	}

	bool just_unfocused(const MouseState& now, const MouseState& before)
	{
		return !now.focused && before.focused;
	}

	void Mouse::on_move(const Vector2I& position)
	{
		this->live_.position = position;
	}

	void Mouse::on_button_down(MouseButton button)
	{
		if (!is_button(button) || this->live_.is_down(button))
		{
			return;
		}
		this->live_.pressed_buttons = static_cast<uint8_t>(
			this->live_.pressed_buttons | bit_of(button));
		this->live_.buttons = static_cast<uint8_t>(
			this->live_.buttons | bit_of(button));
	}

	void Mouse::on_button_up(MouseButton button)
	{
		if (!is_button(button) || !this->live_.is_down(button))
		{
			return;
		}
		this->live_.released_buttons = static_cast<uint8_t>(
			this->live_.released_buttons | bit_of(button));
		this->live_.buttons = static_cast<uint8_t>(
			this->live_.buttons & ~bit_of(button));
	}

	void Mouse::cancel_buttons()
	{
		this->live_.buttons = 0;
		this->live_.pressed_buttons = 0;
		this->live_.released_buttons = 0;
		++this->live_.button_epoch;
	}

	void Mouse::on_wheel(float notches)
	{
		if (!this->live_.focused || !std::isfinite(notches))
		{
			return;
		}
		this->live_.wheel += notches;
	}

	void Mouse::on_wheel_horizontal(float notches)
	{
		if (!this->live_.focused || !std::isfinite(notches))
		{
			return;
		}
		this->live_.wheel_horizontal += notches;
	}

	void Mouse::set_focused(bool focused)
	{
		this->live_.focused = focused;

		if (!focused)
		{
			// Buttons go up, as keys do on focus loss: the button-up after
			// the cursor leaves is delivered elsewhere, so a bit left set here
			// stays set.
			this->cancel_buttons();

			// And the wheel accumulated but not yet polled is dropped. It was
			// turned at this window; delivering it on the frame focus returns
			// would scroll whatever is open then.
			this->live_.wheel = 0.0f;
			this->live_.wheel_horizontal = 0.0f;
			++this->live_.focus_epoch;
		}

		// The position is deliberately left alone. See mouse.h: zero is a real
		// place, and motion() is what keeps the gap honest.
	}

	void Mouse::poll()
	{
		this->previous_ = this->current_;
		this->current_ = this->live_;
		if (!this->current_.focused)
		{
			this->current_.buttons = 0;
			this->current_.pressed_buttons = 0;
			this->current_.released_buttons = 0;
			this->current_.wheel = 0.0f;
			this->current_.wheel_horizontal = 0.0f;
			this->live_.buttons = 0;
		}

		// Held state persists; transitions and wheel input belong to one update.
		this->live_.pressed_buttons = 0;
		this->live_.released_buttons = 0;
		this->live_.wheel = 0.0f;
		this->live_.wheel_horizontal = 0.0f;
	}

	const MouseState& Mouse::state() const
	{
		return this->current_;
	}

	const MouseState& Mouse::previous_state() const
	{
		return this->previous_;
	}

	bool Mouse::held(MouseButton button) const
	{
		return this->current_.focused && this->current_.is_down(button);
	}

	bool Mouse::pressed(MouseButton button) const
	{
		return labrador::pressed(this->current_, this->previous_, button);
	}

	bool Mouse::released(MouseButton button) const
	{
		return labrador::released(this->current_, this->previous_, button);
	}

	const Vector2I& Mouse::position() const
	{
		return this->current_.position;
	}

	Vector2I Mouse::motion() const
	{
		return labrador::motion(this->current_, this->previous_);
	}

	float Mouse::wheel() const
	{
		return this->current_.focused ? this->current_.wheel : 0.0f;
	}

	float Mouse::wheel_horizontal() const
	{
		return this->current_.focused ? this->current_.wheel_horizontal : 0.0f;
	}

	bool Mouse::focused() const
	{
		return this->current_.focused;
	}

	bool Mouse::just_focused() const
	{
		return labrador::just_focused(this->current_, this->previous_);
	}

	bool Mouse::just_unfocused() const
	{
		return labrador::just_unfocused(this->current_, this->previous_);
	}

	std::string_view mouse_button_name(MouseButton button) noexcept
	{
		switch (button)
		{
		case MouseButton::none:
		case MouseButton::count:
			return {};
		case MouseButton::left: return "left";
		case MouseButton::right: return "right";
		case MouseButton::middle: return "middle";
		case MouseButton::x1: return "x1";
		case MouseButton::x2: return "x2";
		}
		return {};
	}

	std::optional<MouseButton> mouse_button_from_name(
		std::string_view name) noexcept
	{
		for (unsigned int index = static_cast<unsigned int>(MouseButton::left);
			index < static_cast<unsigned int>(MouseButton::count); ++index)
		{
			const MouseButton button = static_cast<MouseButton>(index);
			if (mouse_button_name(button) == name)
			{
				return button;
			}
		}
		return std::nullopt;
	}
}
