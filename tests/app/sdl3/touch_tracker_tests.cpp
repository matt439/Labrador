#include "engine/app/sdl3/touch_tracker.h"

#include <doctest/doctest.h>

#include <cstdint>

namespace
{
	TEST_CASE("SdlTouchTracker assigns non-zero unique ids per (touch, finger)")
	{
		labrador::SdlTouchTracker tracker;

		CHECK_FALSE(tracker.find(10u, 1u).has_value());
		CHECK_FALSE(tracker.take(10u, 1u).has_value());

		const std::uint32_t a = tracker.find_or_add(10u, 1u);
		const std::uint32_t b = tracker.find_or_add(10u, 2u);
		const std::uint32_t c = tracker.find_or_add(20u, 1u);

		CHECK(a != 0u);
		CHECK(b != 0u);
		CHECK(c != 0u);
		CHECK(a != b);
		CHECK(a != c);
		CHECK(b != c);

		CHECK(tracker.find_or_add(10u, 1u) == a);
		CHECK(tracker.find(10u, 2u) == b);
		CHECK(tracker.find(20u, 1u) == c);
	}

	TEST_CASE("SdlTouchTracker releases and clears active contacts")
	{
		labrador::SdlTouchTracker tracker;

		const std::uint32_t a = tracker.find_or_add(1u, 100u);
		const std::uint32_t b = tracker.find_or_add(1u, 200u);

		CHECK(tracker.take(1u, 100u) == a);
		CHECK_FALSE(tracker.find(1u, 100u).has_value());
		CHECK_FALSE(tracker.take(1u, 100u).has_value());
		CHECK(tracker.find(1u, 200u) == b);

		const std::uint32_t next = tracker.find_or_add(1u, 100u);
		CHECK(next != 0u);
		CHECK(next != b);

		tracker.clear();
		CHECK_FALSE(tracker.find(1u, 100u).has_value());
		CHECK_FALSE(tracker.find(1u, 200u).has_value());
	}
}
