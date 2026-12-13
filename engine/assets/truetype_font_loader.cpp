#include "engine/assets/truetype_font_loader.h"

#include "engine/assets/json.h"
#include "engine/assets/json_object_keys.h"
#include "engine/render/text_encoding.h"

#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

namespace labrador
{
	namespace
	{
		char32_t parse_codepoint_integer(const JsonValue& value)
		{
			const int raw = value.as_integer();
			if (raw < 0 || raw > 0xFFFF)
			{
				throw std::runtime_error(value.where() +
					" must be an integer code point in [0, 65535].");
			}
			return static_cast<char32_t>(raw);
		}
	}

	TrueTypeFontDefinition read_truetype_font_definition(
		const std::string& directory,
		const std::string& name)
	{
		const std::string path = directory + name + ".json";
		const JsonDocument document = read_json_file(path.c_str());
		const JsonValue root = document.root();

		detail::reject_unknown_keys(root, {
			"file",
			"pixel_height",
			"ranges",
			"characters",
			"padding",
			"stand_in"
		});

		TrueTypeFontDefinition definition;

		const float pixel_height = root.number("pixel_height");
		if (!std::isfinite(pixel_height) || pixel_height <= 0.0f ||
			pixel_height > 512.0f)
		{
			throw std::runtime_error(root.where() +
				" 'pixel_height' must be a positive number <= 512.");
		}
		definition.options.pixel_height = pixel_height;

		if (root.has("file"))
		{
			const std::string file_name = root.identifier("file");
			if (file_name.empty())
			{
				throw std::runtime_error(root.where() +
					" 'file' must be a non-empty filename.");
			}
			definition.font_path = directory + file_name;
		}
		else
		{
			definition.font_path = directory + name + ".ttf";
		}

		if (root.has("ranges"))
		{
			const JsonValue ranges_value = root.array("ranges");
			definition.options.ranges.clear();
			const size_t count = ranges_value.size();
			for (size_t i = 0; i < count; ++i)
			{
				const JsonValue pair = ranges_value.at(i);
				if (pair.size() != 2)
				{
					throw std::runtime_error(pair.where() +
						" must be a 2-element [first, last] array.");
				}
				const char32_t first = parse_codepoint_integer(pair.at(0));
				const char32_t last = parse_codepoint_integer(pair.at(1));
				if (first > last)
				{
					throw std::runtime_error(pair.where() +
						" must satisfy first <= last.");
				}
				definition.options.ranges.push_back(CodepointRange{ first, last });
			}
		}

		if (root.has("characters"))
		{
			const std::string chars = root.string("characters");
			const std::wstring wide = widen(chars);
			for (const wchar_t ch : wide)
			{
				const char32_t cp = static_cast<char32_t>(ch);
				if (cp <= 0xFFFFu)
				{
					definition.options.extra_codepoints.push_back(cp);
				}
			}
		}

		if (root.has("padding"))
		{
			const int padding = root.integer("padding");
			if (padding < 1 || padding > 64)
			{
				throw std::runtime_error(root.where() +
					" 'padding' must be an integer in [1, 64].");
			}
			definition.options.padding = padding;
		}

		if (root.has("stand_in"))
		{
			bool parsed_int = false;
			try
			{
				const int raw = root.integer("stand_in");
				if (raw < 0 || raw > 0xFFFF)
				{
					throw std::runtime_error(root.where() +
						" 'stand_in' must be in [0, 65535].");
				}
				definition.options.stand_in = static_cast<char32_t>(raw);
				parsed_int = true;
			}
			catch (const std::runtime_error&)
			{
				parsed_int = false;
			}
			if (!parsed_int)
			{
				const std::wstring wide = widen(root.string("stand_in"));
				if (wide.size() != 1)
				{
					throw std::runtime_error(root.where() +
						" 'stand_in' string must contain exactly one BMP "
						"character.");
				}
				definition.options.stand_in = static_cast<char32_t>(wide[0]);
			}
		}

		return definition;
	}
}
