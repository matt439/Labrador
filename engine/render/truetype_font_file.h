#pragma once

#include "engine/render/sprite_font_file.h"

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace labrador
{
	// Inclusive Unicode code point range [first, last] inside the Basic
	// Multilingual Plane (U+0000..U+FFFF), matching Font's glyph table.
	struct CodepointRange
	{
		char32_t first = 0;
		char32_t last = 0;
	};

	// Options controlling load-time TrueType-outline (.ttf / .otf) atlas baking.
	//
	// The resulting SpriteFontFile carries a premultiplied RGBA8 atlas
	// (coverage replicated to R=G=B=A) and glyph metrics calibrated to
	// Font::walk_glyph, so a baked TrueType font renders identically through
	// every backend and text primitive without any offline tool step.
	struct TrueTypeFontOptions
	{
		float pixel_height = 16.0f;
		std::vector<CodepointRange> ranges = { { U' ', U'~' } };
		std::vector<char32_t> extra_codepoints;
		char32_t stand_in = 0;
		int padding = 1;
		int max_atlas_side = 4096;
	};

	// Bakes an in-memory TrueType-outline (.ttf / .otf) font into a
	// SpriteFontFile. CFF-based OpenType (OTTO) fonts are rejected.
	//
	// Throws std::invalid_argument for invalid options (non-finite or
	// non-positive pixel_height, pixel_height > 512, padding < 1,
	// max_atlas_side < 64, inverted or non-BMP code point ranges, or an empty
	// code point set). Throws std::runtime_error naming `source_label` if the
	// font data is malformed, produces no glyphs, or cannot fit inside
	// max_atlas_side x max_atlas_side.
	SpriteFontFile bake_truetype_font_bytes(
		std::span<const unsigned char> bytes,
		const TrueTypeFontOptions& options,
		std::string_view source_label = "memory");

	// Reads the TrueType-outline (.ttf / .otf) font at UTF-8 `path` and bakes
	// it into a SpriteFontFile. CFF-based OpenType (OTTO) fonts are rejected.
	//
	// Throws std::out_of_range naming `path` if the file does not exist,
	// std::invalid_argument for invalid options, and std::runtime_error naming
	// `path` if the file cannot be read or decoded.
	SpriteFontFile read_truetype_font_file(const std::string& path,
		const TrueTypeFontOptions& options);
}
