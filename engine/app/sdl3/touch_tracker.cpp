#include "engine/app/sdl3/touch_tracker.h"

#include <cstddef>

namespace labrador
{
	std::uint32_t SdlTouchTracker::find_or_add(std::uint64_t touch_id,
		std::uint64_t finger_id)
	{
		if (const std::optional<std::uint32_t> existing =
				this->find(touch_id, finger_id);
			existing.has_value())
		{
			return *existing;
		}
		std::uint32_t candidate = this->next_point_;
		if (candidate == 0u)
		{
			candidate = 1u;
		}
		while (true)
		{
			bool used = false;
			for (const ActiveTouch& active : this->active_touches_)
			{
				if (active.point == candidate)
				{
					used = true;
					break;
				}
			}
			if (!used)
			{
				break;
			}
			++candidate;
			if (candidate == 0u)
			{
				candidate = 1u;
			}
		}
		this->next_point_ = candidate + 1u;
		if (this->next_point_ == 0u)
		{
			this->next_point_ = 1u;
		}
		this->active_touches_.push_back(ActiveTouch{
			touch_id, finger_id, candidate });
		return candidate;
	}

	std::optional<std::uint32_t> SdlTouchTracker::find(std::uint64_t touch_id,
		std::uint64_t finger_id) const
	{
		for (const ActiveTouch& active : this->active_touches_)
		{
			if (active.touch_id == touch_id &&
				active.finger_id == finger_id)
			{
				return active.point;
			}
		}
		return std::nullopt;
	}

	std::optional<std::uint32_t> SdlTouchTracker::take(std::uint64_t touch_id,
		std::uint64_t finger_id)
	{
		for (std::size_t index = 0u; index < this->active_touches_.size();
			++index)
		{
			if (this->active_touches_[index].touch_id == touch_id &&
				this->active_touches_[index].finger_id == finger_id)
			{
				const std::uint32_t point = this->active_touches_[index].point;
				this->active_touches_.erase(
					this->active_touches_.begin() +
					static_cast<std::ptrdiff_t>(index));
				return point;
			}
		}
		return std::nullopt;
	}

	void SdlTouchTracker::clear() noexcept
	{
		this->active_touches_.clear();
	}
}
