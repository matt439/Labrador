#include "engine/assets/truetype_font_loader.h"

#include "engine/assets/json.h"
#include "engine/assets/json_object_keys.h"
#include "engine/core/file_path.h"
#include "engine/core/utf8.h"

#include <cmath>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace labrador
{
	namespace
	{
		char32_t parse_codepoint_integer(const JsonValue& value)
		{
			const int raw = value.as_integer();
			if (raw < 0 || raw > 0xFFFF || (raw >= 0xD800 && raw <= 0xDFFF))
			{
				throw std::runtime_error(value.where() +
					" must be a BMP Unicode scalar value in [0, 65535] (excluding surrogates).");
			}
			return static_cast<char32_t>(raw);
		}

		std::vector<char32_t> decode_strict_bmp_utf8(
			std::string_view utf8,
			const std::string& context)
		{
			std::vector<char32_t> codepoints;
			size_t index = 0;
			while (index < utf8.size())
			{
				const size_t start = index;
				const char32_t codepoint = next_utf8_code_point(utf8, index);
				const std::string_view consumed = utf8.substr(start, index - start);
				if (codepoint == 0xFFFDu && consumed != "\xEF\xBF\xBD")
				{
					throw std::runtime_error(context +
						" contains ill-formed UTF-8.");
				}
				if (codepoint > 0xFFFFu ||
					(codepoint >= 0xD800u && codepoint <= 0xDFFFu))
				{
					throw std::runtime_error(context +
						" must contain only BMP Unicode scalar values.");
				}
				codepoints.push_back(codepoint);
			}
			return codepoints;
		}
	}

	namespace
	{
		std::string join_asset_path(const std::string& directory,
			const std::string& filename)
		{
			if (directory.empty() || directory.back() == '/' ||
				directory.back() == '\\')
			{
				return directory + filename;
			}
			return directory + "/" + filename;
		}
	}

	TrueTypeFontDefinition read_truetype_font_definition(
		const std::string& directory,
		const std::string& name)
	{
		if (directory.find('\0') != std::string::npos ||
			name.find('\0') != std::string::npos)
		{
			throw std::invalid_argument(
				"read_truetype_font_definition: directory and name must not contain embedded NUL characters.");
		}
		const std::string path = join_asset_path(directory, name + ".json");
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
			const bool has_drive = file_name.size() >= 2u &&
				file_name[1] == ':' &&
				((file_name[0] >= 'A' && file_name[0] <= 'Z') ||
				 (file_name[0] >= 'a' && file_name[0] <= 'z'));
			if (file_name[0] == '/' || file_name[0] == '\\' || has_drive ||
				path_from_utf8(file_name).is_absolute())
			{
				throw std::runtime_error(root.where() +
					" 'file' must be a path relative to the manifest directory.");
			}
			size_t seg_start = 0;
			while (seg_start <= file_name.size())
			{
				size_t seg_end = file_name.find_first_of("/\\", seg_start);
				if (seg_end == std::string::npos)
				{
					seg_end = file_name.size();
				}
				if (file_name.substr(seg_start, seg_end - seg_start) == "..")
				{
					throw std::runtime_error(root.where() +
						" 'file' must not contain '..' path segments.");
				}
				if (seg_end == file_name.size())
				{
					break;
				}
				seg_start = seg_end + 1;
			}
			definition.font_path = join_asset_path(directory, file_name);
		}
		else
		{
			definition.font_path = join_asset_path(directory, name + ".ttf");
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
				if (first <= 0xDFFFu && last >= 0xD800u)
				{
					throw std::runtime_error(pair.where() +
						" must not overlap UTF-16 surrogates [0xD800, 0xDFFF].");
				}
				definition.options.ranges.push_back(CodepointRange{ first, last });
			}
		}

		if (root.has("characters"))
		{
			const std::string characters = root.string("characters");
			const std::vector<char32_t> decoded = decode_strict_bmp_utf8(
				characters, root.where() + " 'characters'");
			definition.options.extra_codepoints.insert(
				definition.options.extra_codepoints.end(),
				decoded.begin(), decoded.end());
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
			int raw_stand_in = 0;
			try
			{
				raw_stand_in = root.integer("stand_in");
				parsed_int = true;
			}
			catch (const std::runtime_error&)
			{
				parsed_int = false;
			}
			if (parsed_int)
			{
				if (raw_stand_in < 0 || raw_stand_in > 0xFFFF ||
					(raw_stand_in >= 0xD800 && raw_stand_in <= 0xDFFF))
				{
					throw std::runtime_error(root.where() +
						" 'stand_in' must be in [0, 65535] and not a surrogate.");
				}
				definition.options.stand_in = static_cast<char32_t>(raw_stand_in);
			}
			else
			{
				std::string stand_in_text;
				try
				{
					stand_in_text = root.string("stand_in");
				}
				catch (const std::runtime_error&)
				{
					throw std::runtime_error(root.where() +
						" 'stand_in' must be an integer code point in [0, 65535] "
						"or a single-character UTF-8 string.");
				}
				const std::vector<char32_t> decoded = decode_strict_bmp_utf8(
					stand_in_text, root.where() + " 'stand_in'");
				if (decoded.size() != 1)
				{
					throw std::runtime_error(root.where() +
						" 'stand_in' string must contain exactly one BMP "
						"character.");
				}
				definition.options.stand_in = decoded[0];
			}
		}

		if (definition.options.ranges.empty() &&
			definition.options.extra_codepoints.empty() &&
			definition.options.stand_in == 0u)
		{
			throw std::runtime_error(root.where() +
				" must request at least one code point.");
		}

		return definition;
	}
}
