#pragma once

#include "engine/render/truetype_font_file.h"

#include <string>

namespace labrador
{
	// A parsed TrueType font definition JSON (`<directory><name>.json`),
	// naming the `.ttf`/`.otf` file to bake and the baking options.
	struct TrueTypeFontDefinition
	{
		std::string font_path;
		TrueTypeFontOptions options;
	};

	// Reads `<directory><name>.json` and validates its schema.
	//
	// Supported keys:
	//   - "pixel_height" (required positive number in (0, 512])
	//   - "file" (optional non-empty string relative to `directory`; defaults
	//     to `<name>.ttf`)
	//   - "ranges" (optional array of [first, last] integer code point pairs;
	//     replaces the default printable ASCII range [32, 126] when present)
	//   - "characters" (optional UTF-8 string of extra code points to include)
	//   - "padding" (optional integer in [1, 64]; default 1)
	//   - "stand_in" (optional integer code point or single-character UTF-8
	//     string; default 0 for automatic '?' / ' ' selection)
	//
	// Unknown or repeated keys throw std::runtime_error. Missing definition
	// files throw std::runtime_error.
	TrueTypeFontDefinition read_truetype_font_definition(
		const std::string& directory,
		const std::string& name);
}
