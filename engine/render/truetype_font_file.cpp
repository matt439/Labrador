#include "engine/render/truetype_font_file.h"

#include "engine/core/file_path.h"
#include "engine/render/texture_format.h"

#include <stb_rect_pack.h>
#include <stb_truetype.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace labrador
{
	namespace
	{
		constexpr float max_truetype_pixel_height = 512.0f;
		constexpr int min_atlas_side = 64;

		struct RasterGlyph
		{
			char32_t character = 0;
			int glyph_index = 0;
			int ix0 = 0;
			int iy0 = 0;
			int width = 0;
			int height = 0;
			float advance_px = 0.0f;
		};

		std::vector<char32_t> collect_codepoints(
			const TrueTypeFontOptions& options)
		{
			if (!std::isfinite(options.pixel_height) ||
				options.pixel_height <= 0.0f ||
				options.pixel_height > max_truetype_pixel_height)
			{
				throw std::invalid_argument(
					"TrueTypeFontOptions::pixel_height must be finite and in "
					"(0, 512].");
			}
			if (options.padding < 1)
			{
				throw std::invalid_argument(
					"TrueTypeFontOptions::padding must be at least 1.");
			}
			if (options.max_atlas_side < min_atlas_side)
			{
				throw std::invalid_argument(
					"TrueTypeFontOptions::max_atlas_side must be at least 64.");
			}

			std::vector<char32_t> codepoints;
			for (const CodepointRange& range : options.ranges)
			{
				if (range.first > range.last || range.last > 0xFFFFu)
				{
					throw std::invalid_argument(
						"TrueTypeFontOptions::ranges must satisfy "
						"first <= last <= U+FFFF.");
				}
				for (char32_t cp = range.first; cp <= range.last; ++cp)
				{
					codepoints.push_back(cp);
				}
			}
			for (const char32_t cp : options.extra_codepoints)
			{
				if (cp > 0xFFFFu)
				{
					throw std::invalid_argument(
						"TrueTypeFontOptions::extra_codepoints must be in the "
						"Basic Multilingual Plane (<= U+FFFF).");
				}
				codepoints.push_back(cp);
			}

			std::sort(codepoints.begin(), codepoints.end());
			codepoints.erase(
				std::unique(codepoints.begin(), codepoints.end()),
				codepoints.end());

			if (codepoints.empty())
			{
				throw std::invalid_argument(
					"TrueTypeFontOptions must request at least one code point.");
			}
			return codepoints;
		}
	}

	SpriteFontFile bake_truetype_font_bytes(
		std::span<const unsigned char> bytes,
		const TrueTypeFontOptions& options,
		std::string_view source_label)
	{
		const std::vector<char32_t> codepoints = collect_codepoints(options);
		const std::string label(source_label);

		if (bytes.empty())
		{
			throw std::runtime_error(
				"TrueType font '" + label + "' is empty.");
		}

		const int font_offset = stbtt_GetFontOffsetForIndex(bytes.data(), 0);
		if (font_offset < 0)
		{
			throw std::runtime_error(
				"TrueType font '" + label + "' has no readable font table.");
		}

		stbtt_fontinfo info = {};
		if (stbtt_InitFont(&info, bytes.data(), font_offset) == 0)
		{
			throw std::runtime_error(
				"TrueType font '" + label + "' could not be parsed.");
		}

		const float scale = stbtt_ScaleForPixelHeight(&info,
			options.pixel_height);
		if (!std::isfinite(scale) || scale <= 0.0f)
		{
			throw std::runtime_error(
				"TrueType font '" + label + "' produced an invalid scale.");
		}

		int ascent = 0;
		int descent = 0;
		int line_gap = 0;
		stbtt_GetFontVMetrics(&info, &ascent, &descent, &line_gap);
		const float baseline =
			std::round(static_cast<float>(ascent) * scale);
		float line_spacing =
			static_cast<float>(ascent - descent + line_gap) * scale;
		if (!std::isfinite(line_spacing) || line_spacing <= 0.0f)
		{
			line_spacing = options.pixel_height;
		}

		std::vector<RasterGlyph> raster_glyphs;
		raster_glyphs.reserve(codepoints.size());
		std::vector<stbrp_rect> pack_rects;
		std::vector<size_t> pack_to_glyph;

		for (const char32_t cp : codepoints)
		{
			const int glyph_index = stbtt_FindGlyphIndex(&info,
				static_cast<int>(cp));
			if (glyph_index == 0)
			{
				continue;
			}

			int advance_width = 0;
			int left_side_bearing = 0;
			stbtt_GetGlyphHMetrics(&info, glyph_index, &advance_width,
				&left_side_bearing);

			int ix0 = 0;
			int iy0 = 0;
			int ix1 = 0;
			int iy1 = 0;
			stbtt_GetGlyphBitmapBox(&info, glyph_index, scale, scale,
				&ix0, &iy0, &ix1, &iy1);

			RasterGlyph entry;
			entry.character = cp;
			entry.glyph_index = glyph_index;
			entry.ix0 = ix0;
			entry.iy0 = iy0;
			entry.width = std::max(0, ix1 - ix0);
			entry.height = std::max(0, iy1 - iy0);
			entry.advance_px = static_cast<float>(advance_width) * scale;

			const size_t raster_index = raster_glyphs.size();
			raster_glyphs.push_back(entry);

			if (entry.width > 0 && entry.height > 0)
			{
				stbrp_rect rect = {};
				rect.id = static_cast<int>(pack_rects.size());
				rect.w = static_cast<stbrp_coord>(
					entry.width + 2 * options.padding);
				rect.h = static_cast<stbrp_coord>(
					entry.height + 2 * options.padding);
				pack_rects.push_back(rect);
				pack_to_glyph.push_back(raster_index);
			}
		}

		if (raster_glyphs.empty())
		{
			throw std::runtime_error(
				"TrueType font '" + label +
				"' contains none of the requested code points.");
		}

		int atlas_width = min_atlas_side;
		int atlas_height = min_atlas_side;
		bool packed = pack_rects.empty();
		std::vector<stbrp_rect> packed_rects;
		std::vector<stbrp_node> nodes;

		while (!packed)
		{
			packed_rects = pack_rects;
			nodes.resize(static_cast<size_t>(atlas_width));
			stbrp_context context = {};
			stbrp_init_target(&context, atlas_width, atlas_height,
				nodes.data(), static_cast<int>(nodes.size()));
			if (stbrp_pack_rects(&context, packed_rects.data(),
				static_cast<int>(packed_rects.size())) != 0)
			{
				packed = true;
				break;
			}

			if (atlas_width <= atlas_height)
			{
				if (atlas_width >= options.max_atlas_side)
				{
					if (atlas_height >= options.max_atlas_side)
					{
						break;
					}
					atlas_height = std::min(atlas_height * 2,
						options.max_atlas_side);
				}
				else
				{
					atlas_width = std::min(atlas_width * 2,
						options.max_atlas_side);
				}
			}
			else
			{
				if (atlas_height >= options.max_atlas_side)
				{
					if (atlas_width >= options.max_atlas_side)
					{
						break;
					}
					atlas_width = std::min(atlas_width * 2,
						options.max_atlas_side);
				}
				else
				{
					atlas_height = std::min(atlas_height * 2,
						options.max_atlas_side);
				}
			}
		}

		if (!packed)
		{
			throw std::runtime_error(
				"TrueType font '" + label +
				"' glyphs do not fit within max_atlas_side (" +
				std::to_string(options.max_atlas_side) + "x" +
				std::to_string(options.max_atlas_side) + ").");
		}

		SpriteFontFile result;
		result.line_spacing = line_spacing;
		result.stand_in = options.stand_in;
		result.atlas.format = TextureFormat::r8g8b8a8_unorm;
		result.atlas.width = atlas_width;
		result.atlas.height = atlas_height;
		result.atlas.levels.push_back(
			texture_level(result.atlas.format, atlas_width, atlas_height, 0));
		result.atlas.pixels.assign(
			static_cast<size_t>(atlas_width) *
			static_cast<size_t>(atlas_height) * 4u, 0u);

		// Map packed positions back onto raster_glyphs.
		std::vector<RectangleI> glyph_subrects(raster_glyphs.size(),
			RectangleI(0, 0, 0, 0));
		std::vector<unsigned char> bitmap;
		for (size_t i = 0; i < packed_rects.size(); ++i)
		{
			const stbrp_rect& rect = packed_rects[i];
			const size_t raster_index = pack_to_glyph[i];
			const RasterGlyph& entry = raster_glyphs[raster_index];

			bitmap.assign(
				static_cast<size_t>(entry.width) *
				static_cast<size_t>(entry.height), 0u);
			stbtt_MakeGlyphBitmap(&info, bitmap.data(), entry.width,
				entry.height, entry.width, scale, scale, entry.glyph_index);

			const int dst_x = static_cast<int>(rect.x) + options.padding;
			const int dst_y = static_cast<int>(rect.y) + options.padding;
			glyph_subrects[raster_index] =
				RectangleI(dst_x, dst_y, entry.width, entry.height);

			for (int row = 0; row < entry.height; ++row)
			{
				const unsigned char* src_row = bitmap.data() +
					static_cast<size_t>(row) * static_cast<size_t>(entry.width);
				unsigned char* dst_row = result.atlas.pixels.data() +
					(static_cast<size_t>(dst_y + row) *
						static_cast<size_t>(atlas_width) +
						static_cast<size_t>(dst_x)) * 4u;
				for (int col = 0; col < entry.width; ++col)
				{
					// Premultiplied white coverage (a, a, a, a).
					const unsigned char alpha = src_row[col];
					dst_row[col * 4 + 0] = alpha;
					dst_row[col * 4 + 1] = alpha;
					dst_row[col * 4 + 2] = alpha;
					dst_row[col * 4 + 3] = alpha;
				}
			}
		}

		result.glyphs.reserve(raster_glyphs.size());
		for (size_t i = 0; i < raster_glyphs.size(); ++i)
		{
			const RasterGlyph& entry = raster_glyphs[i];
			const RectangleI& subrect = glyph_subrects[i];

			Glyph glyph;
			glyph.character = entry.character;
			glyph.subrect = subrect;
			if (entry.width > 0 && entry.height > 0)
			{
				glyph.x_offset = static_cast<float>(entry.ix0);
				glyph.y_offset = baseline + static_cast<float>(entry.iy0);
				glyph.x_advance = entry.advance_px - glyph.x_offset -
					static_cast<float>(subrect.width);
			}
			else
			{
				glyph.x_offset = 0.0f;
				glyph.y_offset = 0.0f;
				glyph.x_advance = entry.advance_px;
			}
			result.glyphs.push_back(glyph);
		}

		return result;
	}

	SpriteFontFile read_truetype_font_file(const std::string& path,
		const TrueTypeFontOptions& options)
	{
		// Validate options before touching the filesystem so option errors
		// always report std::invalid_argument consistently.
		static_cast<void>(collect_codepoints(options));

		const std::filesystem::path native_path = path_from_utf8(path);
		if (!std::filesystem::exists(native_path))
		{
			throw std::out_of_range("No TrueType font file at " + path + ".");
		}

		std::ifstream stream(native_path, std::ios::binary);
		if (!stream)
		{
			throw std::runtime_error(
				"Could not open TrueType font file " + path + ".");
		}

		const std::vector<unsigned char> bytes(
			(std::istreambuf_iterator<char>(stream)),
			std::istreambuf_iterator<char>());
		if (!stream.eof() && stream.fail())
		{
			throw std::runtime_error(
				"Could not read TrueType font file " + path + ".");
		}

		return bake_truetype_font_bytes(bytes, options, path);
	}
}
