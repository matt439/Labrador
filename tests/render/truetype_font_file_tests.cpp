#include <doctest/doctest.h>

#include "engine/render/font.h"
#include "engine/render/truetype_font_file.h"

#include <cmath>
#include <cstddef>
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
