#include "engine/render/truetype_font_file.h"

#include "engine/core/byte_reader.h"
#include "engine/render/texture_data.h"
#include "engine/render/texture_format.h"

#include <stb_rect_pack.h>
#include <stb_truetype.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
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
		constexpr int max_truetype_padding = 64;
		constexpr int min_atlas_side = 64;

		struct SfntTable
		{
			uint32_t offset = 0;
			uint32_t length = 0;
			bool present = false;
		};

		uint16_t read_u16_be(std::span<const unsigned char> bytes, size_t at)
		{
			return static_cast<uint16_t>(
				(static_cast<uint16_t>(bytes[at]) << 8u) |
				static_cast<uint16_t>(bytes[at + 1u]));
		}

		uint32_t read_u32_be(std::span<const unsigned char> bytes, size_t at)
		{
			return (static_cast<uint32_t>(bytes[at]) << 24u) |
				(static_cast<uint32_t>(bytes[at + 1u]) << 16u) |
				(static_cast<uint32_t>(bytes[at + 2u]) << 8u) |
				static_cast<uint32_t>(bytes[at + 3u]);
		}

		constexpr uint32_t sfnt_tag(char a, char b, char c, char d)
		{
			return (static_cast<uint32_t>(static_cast<unsigned char>(a)) << 24u) |
				(static_cast<uint32_t>(static_cast<unsigned char>(b)) << 16u) |
				(static_cast<uint32_t>(static_cast<unsigned char>(c)) << 8u) |
				static_cast<uint32_t>(static_cast<unsigned char>(d));
		}

		bool range_in_bounds(uint64_t offset, uint64_t length, uint64_t total)
		{
			return offset <= total && length <= total - offset;
		}

		// Bounds-checks SFNT/TTC directory and table extents before passing
		// untrusted bytes to stb_truetype (which assumes well-formed tables).
		void validate_sfnt_tables(std::span<const unsigned char> bytes,
			const std::string& label)
		{
			if (bytes.size() > static_cast<size_t>((std::numeric_limits<int>::max)()))
			{
				throw std::runtime_error(
					"TrueType font '" + label + "' exceeds maximum supported size.");
			}
			if (bytes.size() < 12u)
			{
				throw std::runtime_error(
					"TrueType font '" + label + "' is too short to be an SFNT font.");
			}

			size_t font_offset = 0;
			const uint32_t signature = read_u32_be(bytes, 0);
			if (signature == sfnt_tag('t', 't', 'c', 'f'))
			{
				const uint32_t num_fonts = read_u32_be(bytes, 8);
				if (num_fonts == 0u ||
					!range_in_bounds(12u, static_cast<uint64_t>(num_fonts) * 4u, bytes.size()))
				{
					throw std::runtime_error(
						"TrueType font '" + label + "' has a truncated TTC header.");
				}
				font_offset = read_u32_be(bytes, 12);
			}

			if (!range_in_bounds(font_offset, 12u, bytes.size()))
			{
				throw std::runtime_error(
					"TrueType font '" + label + "' offset table is out of bounds.");
			}

			const uint32_t sfnt_version = read_u32_be(bytes, font_offset);
			if (sfnt_version == sfnt_tag('O', 'T', 'T', 'O'))
			{
				throw std::runtime_error(
					"TrueType font '" + label +
					"' uses unsupported CFF/OpenType outlines (TrueType loca/glyf required).");
			}
			if (sfnt_version != 0x00010000u &&
				sfnt_version != sfnt_tag('t', 'r', 'u', 'e'))
			{
				throw std::runtime_error(
					"TrueType font '" + label + "' has an unsupported SFNT header.");
			}

			const uint16_t num_tables = read_u16_be(bytes, font_offset + 4u);
			const uint64_t directory_end = static_cast<uint64_t>(font_offset) + 12u +
				static_cast<uint64_t>(num_tables) * 16u;
			if (num_tables == 0u ||
				!range_in_bounds(static_cast<uint64_t>(font_offset) + 12u,
					static_cast<uint64_t>(num_tables) * 16u, bytes.size()))
			{
				throw std::runtime_error(
					"TrueType font '" + label + "' table directory is truncated.");
			}

			SfntTable head;
			SfntTable hhea;
			SfntTable maxp;
			SfntTable cmap;
			SfntTable hmtx;
			SfntTable loca;
			SfntTable glyf;
			const auto assign_unique = [&label](SfntTable& slot, const SfntTable& table)
			{
				if (slot.present)
				{
					throw std::runtime_error(
						"TrueType font '" + label + "' has duplicate required SFNT tables.");
				}
				slot = table;
			};
			for (size_t i = 0; i < num_tables; ++i)
			{
				const size_t rec = font_offset + 12u + i * 16u;
				const uint32_t tag = read_u32_be(bytes, rec);
				const uint32_t offset = read_u32_be(bytes, rec + 8u);
				const uint32_t length = read_u32_be(bytes, rec + 12u);
				if (tag == sfnt_tag('C', 'F', 'F', ' ') ||
					tag == sfnt_tag('C', 'F', 'F', '2'))
				{
					throw std::runtime_error(
						"TrueType font '" + label +
						"' uses unsupported CFF/OpenType outlines (TrueType loca/glyf required).");
				}
				if (offset == 0u ||
					!range_in_bounds(offset, length, bytes.size()) ||
					(length > 0u && offset < directory_end))
				{
					throw std::runtime_error(
						"TrueType font '" + label + "' table offset or length is out of bounds.");
				}
				const SfntTable table{ offset, length, true };
				if (tag == sfnt_tag('h', 'e', 'a', 'd')) { assign_unique(head, table); }
				else if (tag == sfnt_tag('h', 'h', 'e', 'a')) { assign_unique(hhea, table); }
				else if (tag == sfnt_tag('m', 'a', 'x', 'p')) { assign_unique(maxp, table); }
				else if (tag == sfnt_tag('c', 'm', 'a', 'p')) { assign_unique(cmap, table); }
				else if (tag == sfnt_tag('h', 'm', 't', 'x')) { assign_unique(hmtx, table); }
				else if (tag == sfnt_tag('l', 'o', 'c', 'a')) { assign_unique(loca, table); }
				else if (tag == sfnt_tag('g', 'l', 'y', 'f')) { assign_unique(glyf, table); }
			}

			if (!head.present || head.length < 54u || head.offset < directory_end ||
				!hhea.present || hhea.length < 36u || hhea.offset < directory_end ||
				!maxp.present || maxp.length < 6u || maxp.offset < directory_end ||
				!cmap.present || cmap.length < 4u || cmap.offset < directory_end ||
				!hmtx.present || hmtx.offset < directory_end ||
				!loca.present || loca.offset < directory_end ||
				!glyf.present || glyf.offset < directory_end)
			{
				throw std::runtime_error(
					"TrueType font '" + label + "' is missing required SFNT tables.");
			}

			const uint16_t index_to_loc_format = read_u16_be(bytes, head.offset + 50u);
			if (index_to_loc_format != 0u && index_to_loc_format != 1u)
			{
				throw std::runtime_error(
					"TrueType font '" + label + "' has invalid indexToLocFormat.");
			}

			const uint16_t num_glyphs = read_u16_be(bytes, maxp.offset + 4u);
			const uint16_t num_hmetrics = read_u16_be(bytes, hhea.offset + 34u);
			if (num_glyphs == 0u || num_hmetrics == 0u || num_hmetrics > num_glyphs)
			{
				throw std::runtime_error(
					"TrueType font '" + label + "' has invalid glyph or metric counts.");
			}

			const size_t min_hmtx =
				static_cast<size_t>(num_hmetrics) * 4u +
				static_cast<size_t>(num_glyphs - num_hmetrics) * 2u;
			if (hmtx.length < min_hmtx)
			{
				throw std::runtime_error(
					"TrueType font '" + label + "' hmtx table is truncated.");
			}

			std::vector<uint32_t> glyph_offsets(
				static_cast<size_t>(num_glyphs) + 1u, 0u);
			{
				const size_t entry_size = index_to_loc_format == 0u ? 2u : 4u;
				const size_t min_loca =
					(static_cast<size_t>(num_glyphs) + 1u) * entry_size;
				if (loca.length < min_loca)
				{
					throw std::runtime_error(
						"TrueType font '" + label + "' loca table is truncated.");
				}
				uint32_t previous = 0u;
				for (size_t g = 0; g <= num_glyphs; ++g)
				{
					const size_t at = loca.offset + g * entry_size;
					const uint32_t glyph_offset = index_to_loc_format == 0u
						? static_cast<uint32_t>(read_u16_be(bytes, at)) * 2u
						: read_u32_be(bytes, at);
					if (glyph_offset > glyf.length || glyph_offset < previous)
					{
						throw std::runtime_error(
							"TrueType font '" + label + "' has out-of-bounds loca offsets.");
					}
					// Non-empty glyf entries require the 10-byte glyph header read by stbtt_GetGlyphBox.
					if (g > 0u && glyph_offset > previous && glyph_offset - previous < 10u)
					{
						throw std::runtime_error(
							"TrueType font '" + label + "' has a truncated glyph header.");
					}
					glyph_offsets[g] = glyph_offset;
					previous = glyph_offset;
				}
			}

			// Validate every non-empty simple and compound glyph payload before
			// stb_truetype parses outlines, including cycle/depth checks on
			// compound component graphs.
			enum class VisitState : uint8_t
			{
				unvisited,
				visiting,
				done,
			};
			struct GlyphMetrics
			{
				int subtree_depth = 0;
				uint64_t expanded_components = 0;
				uint64_t expanded_vertices = 0;
			};
			std::vector<VisitState> glyph_state(num_glyphs, VisitState::unvisited);
			std::vector<GlyphMetrics> glyph_metrics(num_glyphs);
			constexpr int max_compound_depth = 32;
			constexpr uint64_t max_expanded_components = 4096u;
			constexpr uint64_t max_expanded_vertices = 65536u;
			const auto sat_add = [](uint64_t a, uint64_t b) -> uint64_t
			{
				const uint64_t max_val = (std::numeric_limits<uint64_t>::max)();
				return b > max_val - a ? max_val : a + b;
			};
			const auto validate_glyph = [&](const auto& self, size_t glyph_index, int depth) -> GlyphMetrics
			{
				if (glyph_index >= num_glyphs)
				{
					throw std::runtime_error(
						"TrueType font '" + label + "' compound glyph references an out-of-range glyph.");
				}
				if (depth > max_compound_depth)
				{
					throw std::runtime_error(
						"TrueType font '" + label + "' compound glyph nesting exceeds limit.");
				}
				if (glyph_state[glyph_index] == VisitState::done)
				{
					const GlyphMetrics& cached = glyph_metrics[glyph_index];
					if (depth + cached.subtree_depth > max_compound_depth)
					{
						throw std::runtime_error(
							"TrueType font '" + label + "' compound glyph nesting exceeds limit.");
					}
					return cached;
				}
				if (glyph_state[glyph_index] == VisitState::visiting)
				{
					throw std::runtime_error(
						"TrueType font '" + label + "' contains a cyclic compound glyph.");
				}
				glyph_state[glyph_index] = VisitState::visiting;

				GlyphMetrics metrics;
				const uint32_t g_start = glyph_offsets[glyph_index];
				const uint32_t g_end = glyph_offsets[glyph_index + 1u];
				if (g_end > g_start)
				{
					const size_t base = glyf.offset + g_start;
					const size_t span = g_end - g_start;
					const int16_t num_contours = static_cast<int16_t>(read_u16_be(bytes, base));
					if (num_contours > 0)
					{
						size_t cursor = 10u;
						const size_t end_pts_bytes = static_cast<size_t>(num_contours) * 2u;
						if (!range_in_bounds(cursor, end_pts_bytes + 2u, span))
						{
							throw std::runtime_error(
								"TrueType font '" + label + "' simple glyph header is truncated.");
						}
						uint16_t prev_end = 0u;
						std::vector<uint16_t> contour_ends(static_cast<size_t>(num_contours), 0u);
						for (int c = 0; c < num_contours; ++c)
						{
							const uint16_t end_pt = read_u16_be(bytes, base + cursor + static_cast<size_t>(c) * 2u);
							if (c > 0 && end_pt <= prev_end)
							{
								throw std::runtime_error(
									"TrueType font '" + label + "' simple glyph endPtsOfContours is not strictly increasing.");
							}
							contour_ends[static_cast<size_t>(c)] = end_pt;
							prev_end = end_pt;
						}
						const size_t num_points = static_cast<size_t>(prev_end) + 1u;
						cursor += end_pts_bytes;
						const uint16_t ins_len = read_u16_be(bytes, base + cursor);
						cursor += 2u;
						if (!range_in_bounds(cursor, ins_len, span))
						{
							throw std::runtime_error(
								"TrueType font '" + label + "' simple glyph instructions are truncated.");
						}
						cursor += ins_len;

						std::vector<uint8_t> flags_list(num_points, 0u);
						size_t pt = 0u;
						while (pt < num_points)
						{
							if (cursor >= span)
							{
								throw std::runtime_error(
									"TrueType font '" + label + "' simple glyph flags are truncated.");
							}
							const uint8_t flag = bytes[base + cursor++];
							uint8_t repeat = 0u;
							if ((flag & 0x08u) != 0u)
							{
								if (cursor >= span)
								{
									throw std::runtime_error(
										"TrueType font '" + label + "' simple glyph flag repeat is truncated.");
								}
								repeat = bytes[base + cursor++];
							}
							const size_t count = static_cast<size_t>(repeat) + 1u;
							if (count > num_points - pt)
							{
								throw std::runtime_error(
									"TrueType font '" + label + "' simple glyph flag repeat overflows point count.");
							}
							for (size_t k = 0; k < count; ++k)
							{
								flags_list[pt++] = flag;
							}
						}

						// Guard stb_truetype against single-point off-curve contours
						// anywhere in a simple glyph (both final OOB read and
						// non-final contour-boundary desynchronization).
						size_t contour_start = 0u;
						for (const uint16_t end_pt : contour_ends)
						{
							const size_t contour_len = static_cast<size_t>(end_pt) + 1u - contour_start;
							if (contour_len == 1u && (flags_list[contour_start] & 0x01u) == 0u)
							{
								throw std::runtime_error(
									"TrueType font '" + label + "' simple glyph contains an invalid single off-curve contour.");
							}
							contour_start = static_cast<size_t>(end_pt) + 1u;
						}

						size_t coord_bytes = 0u;
						for (const uint8_t flag : flags_list)
						{
							if ((flag & 0x02u) != 0u) { coord_bytes += 1u; }
							else if ((flag & 0x10u) == 0u) { coord_bytes += 2u; }
						}
						for (const uint8_t flag : flags_list)
						{
							if ((flag & 0x04u) != 0u) { coord_bytes += 1u; }
							else if ((flag & 0x20u) == 0u) { coord_bytes += 2u; }
						}
						if (!range_in_bounds(cursor, coord_bytes, span))
						{
							throw std::runtime_error(
								"TrueType font '" + label + "' simple glyph coordinates are truncated.");
						}

						// Upper bound on stbtt_vertex records emitted for a simple glyph.
						metrics.expanded_vertices = sat_add(
							static_cast<uint64_t>(num_points) * 2u,
							static_cast<uint64_t>(num_contours) * 2u);
						if (metrics.expanded_vertices > max_expanded_vertices)
						{
							throw std::runtime_error(
								"TrueType font '" + label + "' glyph exceeds expanded vertex limit.");
						}
					}
					else if (num_contours < 0)
					{
						size_t cursor = 10u;
						bool more = true;
						size_t components = 0u;
						while (more)
						{
							if (++components > 1024u)
							{
								throw std::runtime_error(
									"TrueType font '" + label + "' compound glyph has too many components.");
							}
							if (!range_in_bounds(cursor, 4u, span))
							{
								throw std::runtime_error(
									"TrueType font '" + label + "' compound glyph component is truncated.");
							}
							const uint16_t flags = read_u16_be(bytes, base + cursor);
							const uint16_t comp_index = read_u16_be(bytes, base + cursor + 2u);
							cursor += 4u;
							if ((flags & 0x0002u) == 0u)
							{
								throw std::runtime_error(
									"TrueType font '" + label + "' compound glyph uses unsupported point-matching alignment.");
							}
							const size_t arg_bytes = (flags & 0x0001u) != 0u ? 4u : 2u;
							size_t transform_bytes = 0u;
							if ((flags & (1u << 3u)) != 0u) { transform_bytes = 2u; }
							else if ((flags & (1u << 6u)) != 0u) { transform_bytes = 4u; }
							else if ((flags & (1u << 7u)) != 0u) { transform_bytes = 8u; }
							if (!range_in_bounds(cursor, arg_bytes + transform_bytes, span))
							{
								throw std::runtime_error(
									"TrueType font '" + label + "' compound glyph component data is truncated.");
							}
							cursor += arg_bytes + transform_bytes;
							const GlyphMetrics child = self(self, comp_index, depth + 1);
							if (child.subtree_depth + 1 > metrics.subtree_depth)
							{
								metrics.subtree_depth = child.subtree_depth + 1;
							}
							if (depth + metrics.subtree_depth > max_compound_depth)
							{
								throw std::runtime_error(
									"TrueType font '" + label + "' compound glyph nesting exceeds limit.");
							}
							metrics.expanded_components = sat_add(
								metrics.expanded_components,
								sat_add(1u, child.expanded_components));
							metrics.expanded_vertices = sat_add(
								metrics.expanded_vertices,
								child.expanded_vertices);
							if (metrics.expanded_components > max_expanded_components ||
								metrics.expanded_vertices > max_expanded_vertices)
							{
								throw std::runtime_error(
									"TrueType font '" + label + "' compound glyph expansion exceeds safety limit.");
							}
							more = (flags & (1u << 5u)) != 0u;
						}
					}
				}
				glyph_metrics[glyph_index] = metrics;
				glyph_state[glyph_index] = VisitState::done;
				return metrics;
			};
			for (size_t g = 0; g < num_glyphs; ++g)
			{
				static_cast<void>(validate_glyph(validate_glyph, g, 0));
			}

			const uint16_t cmap_records = read_u16_be(bytes, cmap.offset + 2u);
			if (!range_in_bounds(4u, static_cast<uint64_t>(cmap_records) * 8u, cmap.length))
			{
				throw std::runtime_error(
					"TrueType font '" + label + "' cmap encoding table is truncated.");
			}
			for (size_t r = 0; r < cmap_records; ++r)
			{
				const size_t rec_at = cmap.offset + 4u + r * 8u;
				const uint16_t platform_id = read_u16_be(bytes, rec_at);
				const uint16_t encoding_id = read_u16_be(bytes, rec_at + 2u);
				const uint32_t sub_offset = read_u32_be(bytes, rec_at + 4u);
				if (!range_in_bounds(sub_offset, 4u, cmap.length))
				{
					throw std::runtime_error(
						"TrueType font '" + label + "' cmap subtable offset is out of bounds.");
				}
				const size_t abs_sub = cmap.offset + sub_offset;
				const uint16_t format = read_u16_be(bytes, abs_sub);
				const bool selectable = platform_id == 0u ||
					(platform_id == 3u && (encoding_id == 1u || encoding_id == 10u));
				if (format == 0u)
				{
					const uint16_t sub_length = read_u16_be(bytes, abs_sub + 2u);
					if (sub_length < 262u || !range_in_bounds(sub_offset, sub_length, cmap.length))
					{
						throw std::runtime_error(
							"TrueType font '" + label + "' cmap format 0 subtable is truncated.");
					}
				}
				else if (format == 2u && selectable)
				{
					throw std::runtime_error(
						"TrueType font '" + label + "' uses unsupported cmap format 2.");
				}
				else if (format == 4u)
				{
					const uint16_t sub_length = read_u16_be(bytes, abs_sub + 2u);
					if (sub_length < 14u || !range_in_bounds(sub_offset, sub_length, cmap.length))
					{
						throw std::runtime_error(
							"TrueType font '" + label + "' cmap format 4 subtable is truncated.");
					}
					const uint16_t seg_count_x2 = read_u16_be(bytes, abs_sub + 6u);
					const uint16_t search_range = read_u16_be(bytes, abs_sub + 8u);
					const uint16_t entry_selector = read_u16_be(bytes, abs_sub + 10u);
					const uint16_t range_shift = read_u16_be(bytes, abs_sub + 12u);
					if (seg_count_x2 < 2u || (seg_count_x2 % 2u) != 0u)
					{
						throw std::runtime_error(
							"TrueType font '" + label + "' cmap format 4 header is invalid.");
					}
					const size_t seg_count = seg_count_x2 / 2u;
					uint16_t expected_selector = 0u;
					size_t temp = seg_count;
					while (temp > 1u)
					{
						temp >>= 1u;
						++expected_selector;
					}
					const uint32_t expected_search_range = 2u << expected_selector;
					const uint32_t expected_range_shift = seg_count_x2 - expected_search_range;
					if (entry_selector != expected_selector ||
						search_range != expected_search_range ||
						range_shift != expected_range_shift)
					{
						throw std::runtime_error(
							"TrueType font '" + label + "' cmap format 4 search parameters are invalid.");
					}
					const size_t min_fmt4 = 16u + seg_count * 8u;
					if (sub_length < min_fmt4)
					{
						throw std::runtime_error(
							"TrueType font '" + label + "' cmap format 4 segment tables are truncated.");
					}
					const size_t end_base = abs_sub + 14u;
					const size_t start_base = end_base + seg_count * 2u + 2u;
					const size_t range_base = start_base + seg_count * 4u;
					const size_t range_base_in_sub = 16u + seg_count * 6u;
					uint16_t prev_end_code = 0u;
					for (size_t s = 0; s < seg_count; ++s)
					{
						const uint16_t end_code = read_u16_be(bytes, end_base + s * 2u);
						const uint16_t start_code = read_u16_be(bytes, start_base + s * 2u);
						const uint16_t id_range_offset = read_u16_be(bytes, range_base + s * 2u);
						if (start_code > end_code || (s > 0u && end_code <= prev_end_code) ||
							(id_range_offset % 2u) != 0u)
						{
							throw std::runtime_error(
								"TrueType font '" + label + "' cmap format 4 segment is invalid.");
						}
						prev_end_code = end_code;
						if (id_range_offset != 0u)
						{
							const uint64_t glyph_array_offset =
								static_cast<uint64_t>(range_base_in_sub) + s * 2u + id_range_offset;
							const uint64_t span_bytes =
								(static_cast<uint64_t>(end_code) - start_code + 1u) * 2u;
							if (!range_in_bounds(glyph_array_offset, span_bytes, sub_length))
							{
								throw std::runtime_error(
									"TrueType font '" + label + "' cmap format 4 idRangeOffset is out of bounds.");
							}
						}
					}
					if (prev_end_code != 0xFFFFu)
					{
						throw std::runtime_error(
							"TrueType font '" + label + "' cmap format 4 must terminate with 0xFFFF.");
					}
				}
				else if (format == 6u)
				{
					const uint16_t sub_length = read_u16_be(bytes, abs_sub + 2u);
					if (sub_length < 10u || !range_in_bounds(sub_offset, sub_length, cmap.length))
					{
						throw std::runtime_error(
							"TrueType font '" + label + "' cmap format 6 subtable is truncated.");
					}
					const uint16_t entry_count = read_u16_be(bytes, abs_sub + 8u);
					if (!range_in_bounds(10u, static_cast<uint64_t>(entry_count) * 2u, sub_length))
					{
						throw std::runtime_error(
							"TrueType font '" + label + "' cmap format 6 glyph array is truncated.");
					}
				}
				else if (format == 12u || format == 13u)
				{
					if (!range_in_bounds(sub_offset, 16u, cmap.length))
					{
						throw std::runtime_error(
							"TrueType font '" + label + "' cmap format 12/13 header is truncated.");
					}
					const uint32_t sub_length = read_u32_be(bytes, abs_sub + 4u);
					const uint32_t num_groups = read_u32_be(bytes, abs_sub + 12u);
					if (sub_length < 16u ||
						!range_in_bounds(sub_offset, sub_length, cmap.length) ||
						!range_in_bounds(16u, static_cast<uint64_t>(num_groups) * 12u, sub_length))
					{
						throw std::runtime_error(
							"TrueType font '" + label + "' cmap format 12/13 groups are truncated.");
					}
				}
				else if (selectable)
				{
					throw std::runtime_error(
						"TrueType font '" + label + "' uses unsupported cmap format " +
						std::to_string(format) + ".");
				}
			}
		}

		struct RasterGlyph
		{
			char32_t character = 0;
			int glyph_index = 0;
			int ix0 = 0;
			int iy0 = 0;
			int width = 0;
			int height = 0;
			float advance_pixels = 0.0f;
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
			if (options.padding < 1 || options.padding > max_truetype_padding)
			{
				throw std::invalid_argument(
					"TrueTypeFontOptions::padding must be in [1, 64].");
			}
			if (options.max_atlas_side < min_atlas_side ||
				options.max_atlas_side > max_texture_dimension)
			{
				throw std::invalid_argument(
					"TrueTypeFontOptions::max_atlas_side must be in [64, 16384].");
			}
			if (options.stand_in > 0xFFFFu ||
				(options.stand_in >= 0xD800u && options.stand_in <= 0xDFFFu))
			{
				throw std::invalid_argument(
					"TrueTypeFontOptions::stand_in must be a BMP Unicode scalar value.");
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
				for (char32_t codepoint = range.first; codepoint <= range.last; ++codepoint)
				{
					codepoints.push_back(codepoint);
				}
			}
			for (const char32_t codepoint : options.extra_codepoints)
			{
				if (codepoint > 0xFFFFu)
				{
					throw std::invalid_argument(
						"TrueTypeFontOptions::extra_codepoints must be in the "
						"Basic Multilingual Plane (<= U+FFFF).");
				}
				codepoints.push_back(codepoint);
			}
			if (options.stand_in != 0u)
			{
				codepoints.push_back(options.stand_in);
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
		validate_sfnt_tables(bytes, label);

		const int font_offset = stbtt_GetFontOffsetForIndex(bytes.data(), 0);
		if (font_offset < 0)
		{
			throw std::runtime_error(
				"TrueType font '" + label + "' has no readable font table.");
		}

		stbtt_fontinfo info = {};
		if (stbtt_InitFont(&info, bytes.data(), font_offset) == 0 ||
			info.cff.size != 0)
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

		for (const char32_t codepoint : codepoints)
		{
			const int glyph_index = stbtt_FindGlyphIndex(&info,
				static_cast<int>(codepoint));
			if (glyph_index < 0 || glyph_index >= info.numGlyphs)
			{
				throw std::runtime_error(
					"TrueType font '" + label +
					"' mapped a code point to an out-of-range glyph index.");
			}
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
			entry.character = codepoint;
			entry.glyph_index = glyph_index;
			entry.ix0 = ix0;
			entry.iy0 = iy0;
			entry.width = std::max(0, ix1 - ix0);
			entry.height = std::max(0, iy1 - iy0);
			entry.advance_pixels =
				static_cast<float>(static_cast<uint16_t>(advance_width)) * scale;

			const size_t raster_index = raster_glyphs.size();
			raster_glyphs.push_back(entry);

			if (entry.width > 0 && entry.height > 0)
			{
				const int64_t packed_w =
					static_cast<int64_t>(entry.width) +
					2LL * static_cast<int64_t>(options.padding);
				const int64_t packed_h =
					static_cast<int64_t>(entry.height) +
					2LL * static_cast<int64_t>(options.padding);
				if (packed_w > options.max_atlas_side ||
					packed_h > options.max_atlas_side)
				{
					throw std::runtime_error(
						"TrueType font '" + label +
						"' glyph exceeds max_atlas_side (" +
						std::to_string(options.max_atlas_side) + ").");
				}
				stbrp_rect rect = {};
				rect.id = static_cast<int>(pack_rects.size());
				rect.w = static_cast<stbrp_coord>(packed_w);
				rect.h = static_cast<stbrp_coord>(packed_h);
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
					atlas_height = atlas_height > options.max_atlas_side / 2
						? options.max_atlas_side
						: atlas_height * 2;
				}
				else
				{
					atlas_width = atlas_width > options.max_atlas_side / 2
						? options.max_atlas_side
						: atlas_width * 2;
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
					atlas_width = atlas_width > options.max_atlas_side / 2
						? options.max_atlas_side
						: atlas_width * 2;
				}
				else
				{
					atlas_height = atlas_height > options.max_atlas_side / 2
						? options.max_atlas_side
						: atlas_height * 2;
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
		result.stand_in = 0;
		for (const RasterGlyph& entry : raster_glyphs)
		{
			if (entry.character == options.stand_in)
			{
				result.stand_in = options.stand_in;
				break;
			}
		}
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
			if (rect.x < 0 || rect.y < 0 || dst_x < 0 || dst_y < 0 ||
				static_cast<int64_t>(dst_x) + entry.width > atlas_width ||
				static_cast<int64_t>(dst_y) + entry.height > atlas_height)
			{
				throw std::runtime_error(
					"TrueType font '" + label +
					"' packed glyph falls outside the atlas bounds.");
			}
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
				glyph.x_advance = entry.advance_pixels - glyph.x_offset -
					static_cast<float>(subrect.width);
			}
			else
			{
				glyph.x_offset = 0.0f;
				glyph.y_offset = 0.0f;
				glyph.x_advance = entry.advance_pixels;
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

		const std::vector<unsigned char> bytes = read_file_bytes(path);
		return bake_truetype_font_bytes(bytes, options, path);
	}
}
