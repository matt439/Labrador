#pragma once

#include "engine/assets/json.h"

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// Fixed-schema checks private to the asset loaders (manifest, sprite-sheet,
// sound-bank and TrueType font definition loaders).
// JsonValue itself permits caller-owned dictionaries and arbitrary metadata.
namespace labrador::detail
{
	inline std::string json_key_label(const std::string& key)
	{
		constexpr char digits[] = "0123456789abcdef";
		std::string label;
		for (const char character : key)
		{
			const unsigned char byte = static_cast<unsigned char>(character);
			if (byte < 0x20 || byte == 0x7f)
			{
				label += "\\u00";
				label += digits[byte >> 4];
				label += digits[byte & 0x0f];
			}
			else
			{
				if (character == '\\' || character == '\'')
				{
					label += '\\';
				}
				label += character;
			}
		}
		return label;
	}

	// Refuses a key outside `allowed`, and a key written twice: the accessors
	// read the first of two, so a repeated key is a hand edit the file would
	// otherwise disagree with in silence, as an unknown one is.
	inline void reject_unknown_keys(const JsonValue& object,
		std::initializer_list<std::string_view> allowed)
	{
		object.reject_unknown_keys(std::span<const std::string_view>(
			allowed.begin(), allowed.size()));
	}
}
