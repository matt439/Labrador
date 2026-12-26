#include "engine/ui/focus.h"

#include "engine/ui/widget.h"

#include <algorithm>
#include <stdexcept>
#include <utility>
#include <vector>

namespace labrador
{
	FocusGroup::FocusGroup(int slot_count, FocusStyle style) :
		style_(style)
	{
		if (slot_count < 1)
		{
			// Loud, and at construction: a zero-slot group accepts every call
			// and does nothing, which is a menu that ignores the player.
			throw std::invalid_argument(
				"FocusGroup: slot_count must be at least 1");
		}
		this->focused_.assign(static_cast<size_t>(slot_count), -1);
		this->slot_focused_colours_.assign(static_cast<size_t>(slot_count),
			std::nullopt);
	}

	UiWidget* FocusGroup::add(UiWidget* visual, Button::Action on_activate)
	{
		if (visual == nullptr)
		{
			throw std::invalid_argument("FocusGroup::add: null widget");
		}
		if (this->index_of(visual) >= 0)
		{
			throw std::invalid_argument("FocusGroup::add: duplicate widget");
		}
		this->buttons_.emplace_back(visual, std::move(on_activate));

		const int added_index = static_cast<int>(this->buttons_.size()) - 1;
		for (int& slot_focus : this->focused_)
		{
			if (slot_focus < 0)
			{
				slot_focus = added_index;
			}
		}
		if (this->auto_paint_)
		{
			this->refresh_style();
		}
		return visual;
	}

	UiWidget* FocusGroup::add_slot_action(UiWidget* visual,
		Button::SlotAction on_activate)
	{
		if (visual == nullptr)
		{
			throw std::invalid_argument("FocusGroup::add_slot_action: null widget");
		}
		if (this->index_of(visual) >= 0)
		{
			throw std::invalid_argument("FocusGroup::add_slot_action: duplicate widget");
		}
		this->buttons_.emplace_back(visual, std::move(on_activate));

		const int added_index = static_cast<int>(this->buttons_.size()) - 1;
		for (int& slot_focus : this->focused_)
		{
			if (slot_focus < 0)
			{
				slot_focus = added_index;
			}
		}
		if (this->auto_paint_)
		{
			this->refresh_style();
		}
		return visual;
	}

	bool FocusGroup::remove(const UiWidget* widget)
	{
		const int removed = this->index_of(widget);
		if (removed < 0)
		{
			return false;
		}
		this->buttons_.erase(this->buttons_.begin() + removed);
		for (int& slot_focus : this->focused_)
		{
			if (slot_focus > removed)
			{
				--slot_focus;
			}
			else if (slot_focus == removed)
			{
				int fallback = -1;
				const int count = static_cast<int>(this->buttons_.size());
				for (int offset = 0; offset < count; ++offset)
				{
					const int forward = removed + offset;
					if (forward >= 0 && forward < count)
					{
						const Button& candidate =
							this->buttons_[static_cast<size_t>(forward)];
						if (candidate.enabled() && !candidate.visual()->hidden())
						{
							fallback = forward;
							break;
						}
					}
					const int backward = removed - offset - 1;
					if (backward >= 0 && backward < count)
					{
						const Button& candidate =
							this->buttons_[static_cast<size_t>(backward)];
						if (candidate.enabled() && !candidate.visual()->hidden())
						{
							fallback = backward;
							break;
						}
					}
				}
				if (fallback < 0 && count > 0)
				{
					fallback = std::min(removed, count - 1);
				}
				slot_focus = fallback;
			}
		}
		if (this->auto_paint_)
		{
			this->refresh_style();
		}
		return true;
	}

	void FocusGroup::clear()
	{
		this->buttons_.clear();
		std::fill(this->focused_.begin(), this->focused_.end(), -1);
	}

	size_t FocusGroup::size() const
	{
		return this->buttons_.size();
	}

	int FocusGroup::slot_count() const
	{
		return static_cast<int>(this->focused_.size());
	}

	UiWidget* FocusGroup::focused(int slot) const
	{
		const int index = this->focused_.at(static_cast<size_t>(slot));
		return index < 0 ? nullptr
			: this->buttons_[static_cast<size_t>(index)].visual();
	}

	bool FocusGroup::set_focused(int slot, const UiWidget* widget)
	{
		int& slot_focus = this->focused_.at(static_cast<size_t>(slot));
		const int index = this->index_of(widget);
		if (index < 0)
		{
			return false;
		}
		slot_focus = index;
		if (this->auto_paint_)
		{
			this->refresh_style();
		}
		return true;
	}

	bool FocusGroup::move(int slot, Direction direction, bool wrap)
	{
		UiWidget* from = this->focused(slot);
		if (from == nullptr || direction == Direction::none)
		{
			return false;
		}

		// Disabled and hidden entries are not in the candidate list, so the
		// walk lands on the next live row rather than stopping at a dead one.
		// `from` is passed separately and may itself be disabled or hidden -
		// moving off it still works.
		UiWidget* to = nearest_in_direction(*from, direction,
			this->enabled_visuals(), wrap);
		if (to == nullptr || to == from)
		{
			return false;
		}
		return this->set_focused(slot, to);
	}

	bool FocusGroup::step(int slot, int delta, bool wrap)
	{
		const int current = this->focused_.at(static_cast<size_t>(slot));
		if (delta == 0 || this->buttons_.empty())
		{
			return false;
		}
		std::vector<int> reachable;
		reachable.reserve(this->buttons_.size());
		for (size_t i = 0; i < this->buttons_.size(); ++i)
		{
			const Button& button = this->buttons_[i];
			if (button.enabled() && !button.visual()->hidden())
			{
				reachable.push_back(static_cast<int>(i));
			}
		}
		if (reachable.empty())
		{
			return false;
		}
		const int count = static_cast<int>(reachable.size());
		const std::vector<int>::const_iterator found =
			std::find(reachable.begin(), reachable.end(), current);
		int target_pos = 0;
		if (found == reachable.end())
		{
			if (current < 0)
			{
				target_pos = delta > 0 ? 0 : count - 1;
			}
			else
			{
				const std::vector<int>::const_iterator after =
					std::lower_bound(reachable.begin(), reachable.end(), current);
				const int insert_pos = static_cast<int>(after - reachable.begin());
				if (delta > 0)
				{
					const int raw = insert_pos + (delta - 1);
					target_pos = wrap
						? (((raw % count) + count) % count)
						: std::clamp(raw, 0, count - 1);
				}
				else
				{
					const int raw = insert_pos + delta;
					target_pos = wrap
						? (((raw % count) + count) % count)
						: std::clamp(raw, 0, count - 1);
				}
			}
		}
		else
		{
			const int current_pos = static_cast<int>(found - reachable.begin());
			const int raw = current_pos + delta;
			if (wrap)
			{
				target_pos = ((raw % count) + count) % count;
			}
			else
			{
				target_pos = std::clamp(raw, 0, count - 1);
			}
		}
		const int target_index = reachable[static_cast<size_t>(target_pos)];
		if (target_index == current)
		{
			return false;
		}
		this->focused_[static_cast<size_t>(slot)] = target_index;
		if (this->auto_paint_)
		{
			this->refresh_style();
		}
		return true;
	}

	Activation FocusGroup::activate(int slot) const
	{
		const int index = this->focused_.at(static_cast<size_t>(slot));
		if (index < 0)
		{
			return Activation::none;
		}

		const Button& button = this->buttons_[static_cast<size_t>(index)];
		if (!button.enabled() || button.visual()->hidden())
		{
			// Before the action rather than instead of it: a disabled or hidden
			// entry may well have one bound, and the press is being refused,
			// not found to be empty.
			return Activation::refused;
		}
		return button.activate(slot) ? Activation::ran : Activation::none;
	}

	bool FocusGroup::set_enabled(const UiWidget* widget, bool enabled)
	{
		const int index = this->index_of(widget);
		if (index < 0)
		{
			return false;
		}
		this->buttons_[static_cast<size_t>(index)].set_enabled(enabled);

		// The paint is derived, so switching a row off is enough to recolour
		// it. A page doing this per frame - which the live case is - repaints
		// single digits of widgets on a menu, which is what the class comment
		// already priced.
		if (this->auto_paint_)
		{
			this->refresh_style();
		}
		return true;
	}

	bool FocusGroup::enabled(const UiWidget* widget) const
	{
		const int index = this->index_of(widget);
		if (index < 0)
		{
			return false;
		}
		return this->buttons_[static_cast<size_t>(index)].enabled();
	}

	const FocusStyle& FocusGroup::style() const
	{
		return this->style_;
	}

	void FocusGroup::set_style(const FocusStyle& style)
	{
		this->style_ = style;
		if (this->auto_paint_)
		{
			this->refresh_style();
		}
	}

	void FocusGroup::set_slot_focused_colour(int slot, const Colour& colour)
	{
		this->slot_focused_colours_.at(static_cast<size_t>(slot)) = colour;
		if (this->auto_paint_)
		{
			this->refresh_style();
		}
	}

	void FocusGroup::clear_slot_focused_colour(int slot)
	{
		this->slot_focused_colours_.at(static_cast<size_t>(slot)).reset();
		if (this->auto_paint_)
		{
			this->refresh_style();
		}
	}

	void FocusGroup::set_auto_paint(bool enabled)
	{
		this->auto_paint_ = enabled;
	}

	bool FocusGroup::auto_paint() const
	{
		return this->auto_paint_;
	}

	void FocusGroup::refresh_style()
	{
		for (size_t i = 0; i < this->buttons_.size(); i++)
		{
			// Disabled outranks focused, and it has to. The cursor is left
			// where it was when a row is switched off under it, so "focused
			// and disabled" is a state a player reaches by standing still -
			// and painting that row focused would be the screen saying it is
			// available at the moment it refuses to be picked.
			if (!this->buttons_[i].enabled())
			{
				this->buttons_[i].visual()->set_colour(this->style_.disabled);
				continue;
			}

			const int index = static_cast<int>(i);
			bool has_focus = false;
			std::optional<Colour> override_colour;
			for (size_t slot = 0; slot < this->focused_.size(); ++slot)
			{
				if (this->focused_[slot] == index)
				{
					has_focus = true;
					if (!override_colour.has_value() &&
						this->slot_focused_colours_[slot].has_value())
					{
						override_colour = this->slot_focused_colours_[slot];
					}
				}
			}

			this->buttons_[i].visual()->set_colour(has_focus
				? (override_colour.has_value()
					? *override_colour : this->style_.focused)
				: this->style_.unfocused);
		}
	}

	int FocusGroup::index_of(const UiWidget* widget) const
	{
		if (widget == nullptr)
		{
			return -1;
		}
		for (size_t i = 0; i < this->buttons_.size(); i++)
		{
			if (this->buttons_[i].visual() == widget)
			{
				return static_cast<int>(i);
			}
		}
		return -1;
	}

	std::vector<UiWidget*> FocusGroup::enabled_visuals() const
	{
		std::vector<UiWidget*> result;
		result.reserve(this->buttons_.size());
		for (const Button& button : this->buttons_)
		{
			if (button.enabled() && !button.visual()->hidden())
			{
				result.push_back(button.visual());
			}
		}
		return result;
	}
}
