#include <doctest/doctest.h>

#include "engine/render/font.h"
#include "engine/render/truetype_font_file.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

using namespace labrador;

TEST_CASE("read_truetype_font_file bakes a premultiplied RGBA8 atlas with accurate metrics")
{
	TrueTypeFontOptions small_opts;
	small_opts.pixel_height = 16.0f;
	const SpriteFontFile small_file =
		read_truetype_font_file("./content/test_font.ttf", small_opts);

	CHECK(small_file.atlas.format == TextureFormat::r8g8b8a8_unorm);
	CHECK(small_file.atlas.width >= 64);
	CHECK(small_file.atlas.height >= 64);
	CHECK(small_file.line_spacing > 0.0f);
	REQUIRE(small_file.atlas.pixels.size() ==
		static_cast<size_t>(small_file.atlas.width) *
		static_cast<size_t>(small_file.atlas.height) * 4u);

	// Premultiplied white coverage: R == G == B == A for every texel.
	bool premultiplied = true;
	bool has_ink = false;
	for (size_t i = 0; i < small_file.atlas.pixels.size(); i += 4u)
	{
		const unsigned char r = small_file.atlas.pixels[i + 0u];
		const unsigned char g = small_file.atlas.pixels[i + 1u];
		const unsigned char b = small_file.atlas.pixels[i + 2u];
		const unsigned char a = small_file.atlas.pixels[i + 3u];
		if (r != a || g != a || b != a)
		{
			premultiplied = false;
			break;
		}
		if (a > 0u)
		{
			has_ink = true;
		}
	}
	CHECK(premultiplied);
	CHECK(has_ink);

	const Font small_font(TextureHandle(0), small_file.glyphs,
		small_file.line_spacing);
	for (char32_t cp = U' '; cp <= U'~'; ++cp)
	{
		CHECK(small_font.contains(cp));
	}
	const Glyph* space = small_font.find(U' ');
	REQUIRE(space != nullptr);
	CHECK(space->subrect.width == 0);
	CHECK(space->subrect.height == 0);
	CHECK(space->x_advance > 0.0f);

	const Glyph* letter_a = small_font.find(U'A');
	REQUIRE(letter_a != nullptr);
	CHECK(letter_a->subrect.width > 0);
	CHECK(letter_a->subrect.height > 0);

	// Larger pixel height scales measured width and height proportionally.
	TrueTypeFontOptions large_opts;
	large_opts.pixel_height = 32.0f;
	const SpriteFontFile large_file =
		read_truetype_font_file("./content/test_font.ttf", large_opts);
	const Font large_font(TextureHandle(0), large_file.glyphs,
		large_file.line_spacing);

	const Vector2F small_size = small_font.measure(L"Hello World");
	const Vector2F large_size = large_font.measure(L"Hello World");
	CHECK(small_size.x > 0.0f);
	CHECK(small_size.y > 0.0f);
	CHECK(large_size.x > small_size.x * 1.7f);
	CHECK(large_size.y > small_size.y * 1.7f);
}

TEST_CASE("bake_truetype_font_bytes and read_truetype_font_file reject bad inputs")
{
	TrueTypeFontOptions options;

	// Missing file throws std::out_of_range.
	CHECK_THROWS_AS(
		read_truetype_font_file("./content/does_not_exist.ttf", options),
		std::out_of_range);

	// Empty or corrupt bytes throw std::runtime_error.
	const std::vector<unsigned char> empty;
	CHECK_THROWS_AS(bake_truetype_font_bytes(empty, options),
		std::runtime_error);

	const std::vector<unsigned char> garbage = { 1, 2, 3, 4, 5, 6, 7, 8 };
	CHECK_THROWS_AS(bake_truetype_font_bytes(garbage, options, "garbage.ttf"),
		std::runtime_error);

	// Invalid options throw std::invalid_argument.
	TrueTypeFontOptions bad_height;
	bad_height.pixel_height = 0.0f;
	CHECK_THROWS_AS(
		read_truetype_font_file("./content/test_font.ttf", bad_height),
		std::invalid_argument);

	TrueTypeFontOptions bad_padding;
	bad_padding.padding = 0;
	CHECK_THROWS_AS(
		read_truetype_font_file("./content/test_font.ttf", bad_padding),
		std::invalid_argument);

	TrueTypeFontOptions empty_ranges;
	empty_ranges.ranges.clear();
	CHECK_THROWS_AS(
		read_truetype_font_file("./content/test_font.ttf", empty_ranges),
		std::invalid_argument);

	TrueTypeFontOptions inverted_range;
	inverted_range.ranges = { { U'z', U'a' } };
	CHECK_THROWS_AS(
		read_truetype_font_file("./content/test_font.ttf", inverted_range),
		std::invalid_argument);

	TrueTypeFontOptions huge_padding;
	huge_padding.padding = 65;
	CHECK_THROWS_AS(
		read_truetype_font_file("./content/test_font.ttf", huge_padding),
		std::invalid_argument);

	TrueTypeFontOptions huge_atlas;
	huge_atlas.max_atlas_side = 16385;
	CHECK_THROWS_AS(
		read_truetype_font_file("./content/test_font.ttf", huge_atlas),
		std::invalid_argument);

	TrueTypeFontOptions surrogate_stand_in;
	surrogate_stand_in.stand_in = 0xD800u;
	CHECK_THROWS_AS(
		read_truetype_font_file("./content/test_font.ttf", surrogate_stand_in),
		std::invalid_argument);

	TrueTypeFontOptions non_bmp_stand_in;
	non_bmp_stand_in.stand_in = 0x1F600u;
	CHECK_THROWS_AS(
		read_truetype_font_file("./content/test_font.ttf", non_bmp_stand_in),
		std::invalid_argument);

	// Truncated SFNT header with valid magic is rejected before stb_truetype.
	const std::vector<unsigned char> truncated_sfnt = {
		0x00, 0x01, 0x00, 0x00, 0x00, 0x05, 0x00, 0x40,
		0x00, 0x02, 0x00, 0x10, 0x68, 0x65, 0x61, 0x64
	};
	CHECK_THROWS_AS(
		bake_truetype_font_bytes(truncated_sfnt, options, "truncated.ttf"),
		std::runtime_error);

	// Valid stand_in outside requested ranges is baked into result.glyphs.
	TrueTypeFontOptions stand_in_opts;
	stand_in_opts.ranges = { { U'A', U'C' } };
	stand_in_opts.stand_in = U'?';
	const SpriteFontFile with_stand_in =
		read_truetype_font_file("./content/test_font.ttf", stand_in_opts);
	const Font font_with_stand_in(TextureHandle(0), with_stand_in.glyphs,
		with_stand_in.line_spacing);
	CHECK(font_with_stand_in.contains(U'?'));
}

namespace
{
	void append_u16_be(std::vector<unsigned char>& out, uint16_t value)
	{
		out.push_back(static_cast<unsigned char>((value >> 8) & 0xFFu));
		out.push_back(static_cast<unsigned char>(value & 0xFFu));
	}

	void append_u32_be(std::vector<unsigned char>& out, uint32_t value)
	{
		out.push_back(static_cast<unsigned char>((value >> 24) & 0xFFu));
		out.push_back(static_cast<unsigned char>((value >> 16) & 0xFFu));
		out.push_back(static_cast<unsigned char>((value >> 8) & 0xFFu));
		out.push_back(static_cast<unsigned char>(value & 0xFFu));
	}

	struct CraftTable
	{
		uint32_t tag = 0;
		std::vector<unsigned char> data;
	};

	constexpr uint32_t make_tag(char a, char b, char c, char d)
	{
		return (static_cast<uint32_t>(static_cast<unsigned char>(a)) << 24) |
			(static_cast<uint32_t>(static_cast<unsigned char>(b)) << 16) |
			(static_cast<uint32_t>(static_cast<unsigned char>(c)) << 8) |
			static_cast<uint32_t>(static_cast<unsigned char>(d));
	}

	std::vector<unsigned char> build_sfnt(uint32_t version,
		const std::vector<CraftTable>& tables)
	{
		std::vector<unsigned char> out;
		append_u32_be(out, version);
		append_u16_be(out, static_cast<uint16_t>(tables.size()));
		append_u16_be(out, 0);
		append_u16_be(out, 0);
		append_u16_be(out, 0);
		uint32_t offset = static_cast<uint32_t>(12u + tables.size() * 16u);
		for (const CraftTable& table : tables)
		{
			append_u32_be(out, table.tag);
			append_u32_be(out, 0);
			append_u32_be(out, offset);
			append_u32_be(out, static_cast<uint32_t>(table.data.size()));
			offset += static_cast<uint32_t>(table.data.size());
		}
		for (const CraftTable& table : tables)
		{
			out.insert(out.end(), table.data.begin(), table.data.end());
		}
		return out;
	}

	std::vector<CraftTable> minimal_valid_tables(
		const std::vector<unsigned char>& cmap_bytes,
		const std::vector<unsigned char>& loca_bytes,
		const std::vector<unsigned char>& glyf_bytes)
	{
		std::vector<unsigned char> head(54, 0);
		// unitsPerEm = 1000 at offset 18, indexToLocFormat = 0 at offset 50
		head[18] = 0x03;
		head[19] = 0xE8;
		std::vector<unsigned char> hhea(36, 0);
		hhea[5] = 0x08; // ascent = 8
		hhea[35] = 1;   // numberOfHMetrics = 1
		std::vector<unsigned char> maxp(6, 0);
		maxp[5] = 2;    // numGlyphs = 2
		std::vector<unsigned char> hmtx(6, 0);
		hmtx[1] = 10;
		return {
			{ make_tag('h', 'e', 'a', 'd'), head },
			{ make_tag('h', 'h', 'e', 'a'), hhea },
			{ make_tag('m', 'a', 'x', 'p'), maxp },
			{ make_tag('c', 'm', 'a', 'p'), cmap_bytes },
			{ make_tag('h', 'm', 't', 'x'), hmtx },
			{ make_tag('l', 'o', 'c', 'a'), loca_bytes },
			{ make_tag('g', 'l', 'y', 'f'), glyf_bytes },
		};
	}

	std::vector<unsigned char> make_cmap_with_subtable(
		const std::vector<unsigned char>& subtable)
	{
		std::vector<unsigned char> cmap;
		append_u16_be(cmap, 0); // version
		append_u16_be(cmap, 1); // numTables
		append_u16_be(cmap, 3); // platformID Windows
		append_u16_be(cmap, 1); // encodingID Unicode BMP
		append_u32_be(cmap, 12); // subtable offset
		cmap.insert(cmap.end(), subtable.begin(), subtable.end());
		return cmap;
	}
}

TEST_CASE("bake_truetype_font_bytes rejects malformed SFNT, CFF, cmap, glyf, and glyph indices")
{
	TrueTypeFontOptions options;
	options.ranges = { { U'A', U'A' } };

	const std::vector<unsigned char> ok_loca = { 0, 0, 0, 0, 0, 0 };
	const std::vector<unsigned char> ok_glyf(12, 0);
	std::vector<unsigned char> ok_cmap_sub;
	// Valid cmap format 4 mapping U'A' (65) -> glyph 1
	append_u16_be(ok_cmap_sub, 4);  // format
	append_u16_be(ok_cmap_sub, 32); // length
	append_u16_be(ok_cmap_sub, 0);  // language
	append_u16_be(ok_cmap_sub, 4);  // segCountX2 (2 segments)
	append_u16_be(ok_cmap_sub, 4);  // searchRange
	append_u16_be(ok_cmap_sub, 1);  // entrySelector
	append_u16_be(ok_cmap_sub, 0);  // rangeShift
	append_u16_be(ok_cmap_sub, 65);
	append_u16_be(ok_cmap_sub, 0xFFFFu);
	append_u16_be(ok_cmap_sub, 0);  // reservedPad
	append_u16_be(ok_cmap_sub, 65);
	append_u16_be(ok_cmap_sub, 0xFFFFu);
	append_u16_be(ok_cmap_sub, static_cast<uint16_t>(65536 - 64)); // idDelta -> 1
	append_u16_be(ok_cmap_sub, 1);
	append_u16_be(ok_cmap_sub, 0);  // idRangeOffset
	append_u16_be(ok_cmap_sub, 0);
	const std::vector<unsigned char> ok_cmap = make_cmap_with_subtable(ok_cmap_sub);

	// 1. OTTO/CFF font rejected.
	const std::vector<unsigned char> otto = build_sfnt(
		make_tag('O', 'T', 'T', 'O'),
		minimal_valid_tables(ok_cmap, ok_loca, ok_glyf));
	CHECK_THROWS_AS(bake_truetype_font_bytes(otto, options, "cff.otf"),
		std::runtime_error);

	// 2. Duplicate required SFNT tag rejected.
	std::vector<CraftTable> dup_tables = minimal_valid_tables(ok_cmap, ok_loca, ok_glyf);
	dup_tables.push_back(dup_tables[0]);
	const std::vector<unsigned char> dup_sfnt = build_sfnt(0x00010000u, dup_tables);
	CHECK_THROWS_AS(bake_truetype_font_bytes(dup_sfnt, options, "dup.ttf"),
		std::runtime_error);

	// 3. Non-empty glyf span shorter than 10 bytes rejected.
	const std::vector<unsigned char> short_loca = { 0, 0, 0, 0, 0, 4 };
	const std::vector<unsigned char> short_glyf(8, 0);
	const std::vector<unsigned char> short_glyf_sfnt = build_sfnt(
		0x00010000u, minimal_valid_tables(ok_cmap, short_loca, short_glyf));
	CHECK_THROWS_AS(bake_truetype_font_bytes(short_glyf_sfnt, options, "short_glyf.ttf"),
		std::runtime_error);

	// 4. Truncated/unsupported cmap subtables rejected (fmt 0, fmt 2, fmt 4, fmt 6).
	for (uint16_t format : { uint16_t(0), uint16_t(2), uint16_t(4), uint16_t(6) })
	{
		CAPTURE(format);
		std::vector<unsigned char> bad_sub;
		append_u16_be(bad_sub, format);
		append_u16_be(bad_sub, 8);
		append_u16_be(bad_sub, 0);
		append_u16_be(bad_sub, 0);
		const std::vector<unsigned char> bad_sfnt = build_sfnt(
			0x00010000u, minimal_valid_tables(make_cmap_with_subtable(bad_sub), ok_loca, ok_glyf));
		CHECK_THROWS_AS(bake_truetype_font_bytes(bad_sfnt, options, "bad_cmap.ttf"),
			std::runtime_error);
	}

	// 5. Out-of-range glyph index mapped by cmap format 4 rejected before stbtt_GetGlyphHMetrics.
	std::vector<unsigned char> oob_sub = ok_cmap_sub;
	// Overwrite idDelta for segment 0 so U'A' (65) maps to glyph 10 (>= numGlyphs=2).
	oob_sub[24] = static_cast<unsigned char>((static_cast<uint16_t>(65536 - 55) >> 8) & 0xFFu);
	oob_sub[25] = static_cast<unsigned char>(static_cast<uint16_t>(65536 - 55) & 0xFFu);
	const std::vector<unsigned char> oob_sfnt = build_sfnt(
		0x00010000u, minimal_valid_tables(make_cmap_with_subtable(oob_sub), ok_loca, ok_glyf));
	CHECK_THROWS_AS(bake_truetype_font_bytes(oob_sfnt, options, "oob_glyph.ttf"),
		std::runtime_error);

	// 6. F015: 'typ1', CFF table, and zero-offset glyf table rejected.
	const std::vector<unsigned char> typ1 = build_sfnt(
		make_tag('t', 'y', 'p', '1'),
		minimal_valid_tables(ok_cmap, ok_loca, ok_glyf));
	CHECK_THROWS_AS(bake_truetype_font_bytes(typ1, options, "typ1.ttf"),
		std::runtime_error);

	std::vector<CraftTable> cff_tables = minimal_valid_tables(ok_cmap, ok_loca, ok_glyf);
	cff_tables.push_back({ make_tag('C', 'F', 'F', ' '), std::vector<unsigned char>(16, 0) });
	CHECK_THROWS_AS(bake_truetype_font_bytes(build_sfnt(0x00010000u, cff_tables), options, "cff_table.ttf"),
		std::runtime_error);

	std::vector<unsigned char> zero_glyf_sfnt = build_sfnt(
		0x00010000u, minimal_valid_tables(ok_cmap, ok_loca, ok_glyf));
	// Table 6 is glyf; offset field is at 12 + 6 * 16 + 8 = 116.
	zero_glyf_sfnt[116] = 0;
	zero_glyf_sfnt[117] = 0;
	zero_glyf_sfnt[118] = 0;
	zero_glyf_sfnt[119] = 0;
	CHECK_THROWS_AS(bake_truetype_font_bytes(zero_glyf_sfnt, options, "zero_glyf.ttf"),
		std::runtime_error);

	// 7. F014: cmap format 4 with invalid rangeShift or unsupported selectable format 8 rejected.
	std::vector<unsigned char> bad_search_sub = ok_cmap_sub;
	bad_search_sub[12] = 0;
	bad_search_sub[13] = 4; // rangeShift = 4 instead of 0
	CHECK_THROWS_AS(bake_truetype_font_bytes(
		build_sfnt(0x00010000u, minimal_valid_tables(make_cmap_with_subtable(bad_search_sub), ok_loca, ok_glyf)),
		options, "bad_fmt4_search.ttf"), std::runtime_error);

	std::vector<unsigned char> fmt8_sub(16, 0);
	fmt8_sub[1] = 8;
	CHECK_THROWS_AS(bake_truetype_font_bytes(
		build_sfnt(0x00010000u, minimal_valid_tables(make_cmap_with_subtable(fmt8_sub), ok_loca, ok_glyf)),
		options, "cmap_fmt8.ttf"), std::runtime_error);

	// 8. F013: truncated simple glyph, truncated compound glyph, unsupported compound flags, and cyclic compound.
	const std::vector<unsigned char> glyph1_loca = { 0, 0, 0, 0, 0, 6 };
	// Simple glyph claiming 2 contours inside 12 bytes (truncated endPtsOfContours).
	std::vector<unsigned char> trunc_simple(12, 0);
	trunc_simple[1] = 2;
	CHECK_THROWS_AS(bake_truetype_font_bytes(
		build_sfnt(0x00010000u, minimal_valid_tables(ok_cmap, glyph1_loca, trunc_simple)),
		options, "trunc_simple.ttf"), std::runtime_error);

	// 10-byte compound glyph (no component record).
	const std::vector<unsigned char> glyph1_10_loca = { 0, 0, 0, 0, 0, 5 };
	std::vector<unsigned char> trunc_compound(10, 0);
	trunc_compound[0] = 0xFF;
	trunc_compound[1] = 0xFF;
	CHECK_THROWS_AS(bake_truetype_font_bytes(
		build_sfnt(0x00010000u, minimal_valid_tables(ok_cmap, glyph1_10_loca, trunc_compound)),
		options, "trunc_compound.ttf"), std::runtime_error);

	// Compound glyph with matching-point alignment (!(flags & 2)) rejected.
	const std::vector<unsigned char> glyph1_16_loca = { 0, 0, 0, 0, 0, 8 };
	std::vector<unsigned char> match_compound(16, 0);
	match_compound[0] = 0xFF;
	match_compound[1] = 0xFF;
	match_compound[13] = 0; // gidx = 0, flags = 0 (!(flags & 2))
	CHECK_THROWS_AS(bake_truetype_font_bytes(
		build_sfnt(0x00010000u, minimal_valid_tables(ok_cmap, glyph1_16_loca, match_compound)),
		options, "match_compound.ttf"), std::runtime_error);

	// Self-referencing cyclic compound glyph rejected.
	std::vector<unsigned char> cyclic_compound(16, 0);
	cyclic_compound[0] = 0xFF;
	cyclic_compound[1] = 0xFF;
	cyclic_compound[11] = 0x02; // ARGS_ARE_XY_VALUES
	cyclic_compound[13] = 1;    // gidx = 1 (self)
	CHECK_THROWS_AS(bake_truetype_font_bytes(
		build_sfnt(0x00010000u, minimal_valid_tables(ok_cmap, glyph1_16_loca, cyclic_compound)),
		options, "cyclic_compound.ttf"), std::runtime_error);
}

TEST_CASE("truetype validation rejects cmap format 2 and compound DAG amplification")
{
	TrueTypeFontOptions options;
	options.pixel_height = 16.0f;
	options.ranges = { { U'A', U'A' } };

	std::vector<unsigned char> ok_cmap_sub = {
		0, 4, 0, 24, 0, 0,
		0, 2, 0, 2, 0, 0, 0, 0,
		0, 65, 0, 0,
		0, 65,
		0, static_cast<unsigned char>((1 - 65) >> 8),
		static_cast<unsigned char>((1 - 65) & 0xFF),
		0, 0,
	};
	ok_cmap_sub[3] = static_cast<unsigned char>(ok_cmap_sub.size());
	const std::vector<unsigned char> ok_cmap = make_cmap_with_subtable(ok_cmap_sub);
	const std::vector<unsigned char> ok_loca = { 0, 0, 0, 0, 0, 0 };
	const std::vector<unsigned char> ok_glyf;

	// Selectable cmap format 2 must be rejected.
	std::vector<unsigned char> fmt2_sub(16, 0);
	fmt2_sub[1] = 2;
	CHECK_THROWS_AS(bake_truetype_font_bytes(
		build_sfnt(0x00010000u, minimal_valid_tables(make_cmap_with_subtable(fmt2_sub), ok_loca, ok_glyf)),
		options, "cmap_fmt2.ttf"), std::runtime_error);

	// Binary DAG of compound glyphs: 14 levels each referencing the previous
	// glyph twice expands to 2^13 = 8192 leaf components (> 4096 cap).
	const std::vector<unsigned char> dag_head = {
		0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0x5F, 0x0F, 0x3C, 0xF5,
		0, 0, 3, 0xE8,
		0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0,
	};
	const std::vector<unsigned char> dag_hhea(36, 0);
	std::vector<unsigned char> dag_hhea_mut = dag_hhea;
	dag_hhea_mut[5] = 100;
	dag_hhea_mut[35] = 1;
	const std::vector<unsigned char> dag_hmtx = { 0, 100, 0, 0 };
	const unsigned int num_glyphs = 15;
	std::vector<unsigned char> dag_maxp(6, 0);
	dag_maxp[1] = 1;
	dag_maxp[5] = static_cast<unsigned char>(num_glyphs);

	std::vector<unsigned char> dag_glyf;
	std::vector<unsigned char> dag_loca;
	auto push_loca = [&dag_loca](std::size_t off)
	{
		const std::uint16_t half = static_cast<std::uint16_t>(off / 2);
		dag_loca.push_back(static_cast<unsigned char>(half >> 8));
		dag_loca.push_back(static_cast<unsigned char>(half & 0xFF));
	};
	push_loca(0);
	// Glyph 0: empty.
	push_loca(dag_glyf.size());
	// Glyphs 1..14: each references (g-1) twice with MORE_COMPONENTS (0x20) | ARGS_ARE_XY_VALUES (0x02).
	for (unsigned int g = 1; g < num_glyphs; ++g)
	{
		const unsigned char prev = static_cast<unsigned char>(g - 1);
		const std::vector<unsigned char> comp = {
			0xFF, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0,
			0x00, 0x22, 0x00, prev, 0, 0,
			0x00, 0x02, 0x00, prev, 0, 0,
		};
		dag_glyf.insert(dag_glyf.end(), comp.begin(), comp.end());
		push_loca(dag_glyf.size());
	}

	std::vector<unsigned char> dag_cmap_sub = {
		0, 4, 0, 26, 0, 0,
		0, 2, 0, 2, 0, 0, 0, 0,
		0, 65, 0, 0,
		0, 65,
		0, static_cast<unsigned char>((14 - 65) >> 8),
		static_cast<unsigned char>((14 - 65) & 0xFF),
		0, 0,
	};
	dag_cmap_sub[3] = static_cast<unsigned char>(dag_cmap_sub.size());
	const std::vector<CraftTable> dag_tables = {
		{ make_tag('c', 'm', 'a', 'p'), make_cmap_with_subtable(dag_cmap_sub) },
		{ make_tag('g', 'l', 'y', 'f'), dag_glyf },
		{ make_tag('h', 'e', 'a', 'd'), dag_head },
		{ make_tag('h', 'h', 'e', 'a'), dag_hhea_mut },
		{ make_tag('h', 'm', 't', 'x'), dag_hmtx },
		{ make_tag('l', 'o', 'c', 'a'), dag_loca },
		{ make_tag('m', 'a', 'x', 'p'), dag_maxp },
	};
	CHECK_THROWS_AS(bake_truetype_font_bytes(
		build_sfnt(0x00010000u, dag_tables), options, "dag_bomb.ttf"),
		std::runtime_error);
}
