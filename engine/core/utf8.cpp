#include "engine/core/utf8.h"

namespace labrador
{
	namespace
	{
		constexpr char32_t replacement_character = 0xFFFDu;

		char utf8_byte(char32_t bits)
		{
			return static_cast<char>(static_cast<unsigned char>(bits));
		}

		// The length of the sequence a lead byte opens, or 0 for a byte that
		// cannot open one: a continuation byte, overlong leads C0/C1, and
		// F5..FF (past U+10FFFF).
		std::size_t sequence_length(unsigned char lead)
		{
			if (lead < 0x80)
			{
				return 1;
			}
			if (lead >= 0xC2 && lead <= 0xDF)
			{
				return 2;
			}
			if (lead >= 0xE0 && lead <= 0xEF)
			{
				return 3;
			}
			if (lead >= 0xF0 && lead <= 0xF4)
			{
				return 4;
			}
			return 0;
		}

		// Whether `byte` may follow `lead` as the sequence's second byte.
		bool valid_second(unsigned char lead, unsigned char byte)
		{
			switch (lead)
			{
			case 0xE0: return byte >= 0xA0 && byte <= 0xBF;
			case 0xED: return byte >= 0x80 && byte <= 0x9F;
			case 0xF0: return byte >= 0x90 && byte <= 0xBF;
			case 0xF4: return byte >= 0x80 && byte <= 0x8F;
			default:   return byte >= 0x80 && byte <= 0xBF;
			}
		}
	}

	char32_t next_utf8_code_point(std::string_view utf8, std::size_t& index)
	{
		if (index >= utf8.size())
		{
			return replacement_character;
		}

		const unsigned char lead = static_cast<unsigned char>(utf8[index]);
		const std::size_t length = sequence_length(lead);
		if (length == 0)
		{
			++index;
			return replacement_character;
		}
		if (length == 1)
		{
			++index;
			return static_cast<char32_t>(lead);
		}

		char32_t code_point =
			static_cast<char32_t>(lead & (0xFF >> (length + 1)));
		std::size_t consumed = 1;
		while (consumed < length && index + consumed < utf8.size())
		{
			const unsigned char byte =
				static_cast<unsigned char>(utf8[index + consumed]);
			const bool continuation = byte >= 0x80 && byte <= 0xBF;
			if (consumed == 1 && continuation && !valid_second(lead, byte))
			{
				++consumed;
				break;
			}
			if (!continuation)
			{
				break;
			}
			code_point = (code_point << 6) | (byte & 0x3F);
			++consumed;
		}

		index += consumed;
		return consumed == length ? code_point : replacement_character;
	}

	void append_utf8(std::string& text, char32_t code_point)
	{
		char32_t value = code_point;

		// The surrogate range is not a character in its own right - it only
		// exists to encode astral planes in UTF-16 - so one arriving here
		// means the pairing upstream did not happen.
		if (value > 0x10FFFFu || (value >= 0xD800u && value <= 0xDFFFu))
		{
			value = replacement_character;
		}

		if (value < 0x80u)
		{
			text.push_back(utf8_byte(value));
		}
		else if (value < 0x800u)
		{
			text.push_back(utf8_byte(0xC0u | (value >> 6)));
			text.push_back(utf8_byte(0x80u | (value & 0x3Fu)));
		}
		else if (value < 0x10000u)
		{
			text.push_back(utf8_byte(0xE0u | (value >> 12)));
			text.push_back(utf8_byte(0x80u | ((value >> 6) & 0x3Fu)));
			text.push_back(utf8_byte(0x80u | (value & 0x3Fu)));
		}
		else
		{
			text.push_back(utf8_byte(0xF0u | (value >> 18)));
			text.push_back(utf8_byte(0x80u | ((value >> 12) & 0x3Fu)));
			text.push_back(utf8_byte(0x80u | ((value >> 6) & 0x3Fu)));
			text.push_back(utf8_byte(0x80u | (value & 0x3Fu)));
		}
	}
}
