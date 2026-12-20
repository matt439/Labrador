#pragma once

#include <cstdint>
#include <optional>
#include <vector>

namespace labrador
{
	// Maps active (touch_id, finger_id) pairs to non-zero engine touch point
	// IDs, skipping IDs still held by another active contact across wraparound.
	class SdlTouchTracker
	{
	public:
		std::uint32_t find_or_add(std::uint64_t touch_id,
			std::uint64_t finger_id);
		std::optional<std::uint32_t> find(std::uint64_t touch_id,
			std::uint64_t finger_id) const;
		std::optional<std::uint32_t> take(std::uint64_t touch_id,
			std::uint64_t finger_id);
		void clear() noexcept;

	private:
		struct ActiveTouch
		{
			std::uint64_t touch_id = 0u;
			std::uint64_t finger_id = 0u;
			std::uint32_t point = 0u;
		};

		std::vector<ActiveTouch> active_touches_;
		std::uint32_t next_point_ = 1u;
	};
}
