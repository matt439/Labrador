#include "engine/render/text_encoding.h"
#include "engine/core/utf8.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace labrador
{
	namespace
	{
		constexpr char32_t replacement_character = 0xFFFD;

		// UTF-16 whatever the width of wchar_t, which is 16 bits under MSVC
		// and 32 under clang on every other platform. text_encoding.h says
		// the render module counts in UTF-16 units, so a character past the
		// basic plane is two of them on every platform rather than one on
		// some.
		void append_utf16(std::wstring& wide, char32_t code_point)
		{
			if (code_point < 0x10000)
			{
				wide += static_cast<wchar_t>(code_point);
				return;
			}
			const char32_t offset = code_point - 0x10000;
			wide += static_cast<wchar_t>(0xD800 + (offset >> 10));
			wide += static_cast<wchar_t>(0xDC00 + (offset & 0x3FF));
		}

		bool high_surrogate(char32_t unit)
		{
			return unit >= 0xD800 && unit <= 0xDBFF;
		}

		bool low_surrogate(char32_t unit)
		{
			return unit >= 0xDC00 && unit <= 0xDFFF;
		}
	}

	// Each ill-formed run becomes one U+FFFD, sharing next_utf8_code_point()
	// with Font's UTF-8 glyph walk so narrow rendering and widen() cannot drift.
	std::wstring widen(std::string_view utf8)
	{
		std::wstring wide;
		wide.reserve(utf8.size());

		std::size_t index = 0;
		while (index < utf8.size())
		{
			append_utf16(wide, next_utf8_code_point(utf8, index));
		}
		return wide;
	}

	std::string narrow(std::wstring_view wide)
	{
		std::string utf8;
		utf8.reserve(wide.size());

		std::size_t index = 0;
		while (index < wide.size())
		{
			const char32_t unit = static_cast<char32_t>(wide[index]);
			++index;
			if (high_surrogate(unit) && index < wide.size() &&
				low_surrogate(static_cast<char32_t>(wide[index])))
			{
				const char32_t low = static_cast<char32_t>(wide[index]);
				++index;
				append_utf8(utf8,
					0x10000 + ((unit - 0xD800) << 10) + (low - 0xDC00));
			}
			else if (high_surrogate(unit) || low_surrogate(unit) ||
				unit > 0x10FFFF)
			{
				append_utf8(utf8, replacement_character);
			}
			else
			{
				append_utf8(utf8, unit);
			}
		}
		return utf8;
	}
}
