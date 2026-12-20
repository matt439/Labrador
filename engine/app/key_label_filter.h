#pragma once

namespace labrador::detail
{
	// True for control characters and line/paragraph separators that must never
	// appear in a displayed key label.
	constexpr bool is_key_label_control(char32_t point) noexcept
	{
		return point < 0x20u || (point >= 0x7fu && point <= 0x9fu) ||
			point == 0x2028u || point == 0x2029u;
	}
}
