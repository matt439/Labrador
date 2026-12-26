#include <doctest/doctest.h>

#include "engine/assets/asset_manifest.h"
#include "engine/assets/resource_loader.h"
#include "engine/assets/truetype_font_loader.h"
#include "engine/core/file_path.h"
#include "engine/render/render_resources.h"
#include "engine/render/renderer.h"
#include "tests/scratch_file.h"

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

using namespace labrador;

namespace
{
	struct TempDirectory
	{
		labrador_tests::ScratchFolder folder;
		const std::filesystem::path& path;

		explicit TempDirectory(const std::string& name) :
			folder(name),
			path(folder.path())
		{
		}

		std::string dir_string() const
		{
			const std::u8string utf8 = this->path.generic_u8string();
			std::string directory(reinterpret_cast<const char*>(utf8.data()), utf8.size());
			if (!directory.empty() && directory.back() != '/')
			{
				directory.push_back('/');
			}
			return directory;
		}

		void write_file(const std::string& filename, const std::string& text) const
		{
			std::ofstream out(this->path / filename, std::ios::binary);
			REQUIRE(out.good());
			out << text;
			out.flush();
			REQUIRE(out.good());
		}
	};
}

TEST_CASE("read_truetype_font_definition parses defaults, custom options, and rejects unknown keys")
{
	TempDirectory temp("labrador_ttf_def_tests");

	CHECK_THROWS_AS(read_truetype_font_definition(temp.dir_string(), "missing"),
		std::runtime_error);

	temp.write_file("ui_20.json", R"({
		"pixel_height": 20
	})");
	const TrueTypeFontDefinition minimal =
		read_truetype_font_definition(temp.dir_string(), "ui_20");
	CHECK(minimal.font_path == temp.dir_string() + "ui_20.ttf");
	CHECK(minimal.options.pixel_height == doctest::Approx(20.0f));
	CHECK(minimal.options.padding == 1);
	CHECK(minimal.options.stand_in == 0);
	REQUIRE(minimal.options.ranges.size() == 1);
	CHECK(minimal.options.ranges[0].first == U' ');
	CHECK(minimal.options.ranges[0].last == U'~');

	temp.write_file("custom.json", R"({
		"file": "shared.ttf",
		"pixel_height": 28.5,
		"ranges": [[48, 57], [65, 90]],
		"characters": "!?",
		"padding": 2,
		"stand_in": "?"
	})");
	const TrueTypeFontDefinition custom =
		read_truetype_font_definition(temp.dir_string(), "custom");
	CHECK(custom.font_path == temp.dir_string() + "shared.ttf");
	CHECK(custom.options.pixel_height == doctest::Approx(28.5f));
	CHECK(custom.options.padding == 2);
	CHECK(custom.options.stand_in == U'?');
	REQUIRE(custom.options.ranges.size() == 2);
	CHECK(custom.options.ranges[0].first == U'0');
	CHECK(custom.options.ranges[0].last == U'9');
	CHECK(custom.options.ranges[1].first == U'A');
	CHECK(custom.options.ranges[1].last == U'Z');
	REQUIRE(custom.options.extra_codepoints.size() == 2);
	CHECK(custom.options.extra_codepoints[0] == U'!');
	CHECK(custom.options.extra_codepoints[1] == U'?');

	const struct ValidationCase
	{
		const char* name;
		const char* json;
	} invalid_cases[] = {
		{ "empty_file.json", R"({"file":"","pixel_height":16})" },
		{ "bad_padding.json", R"({"pixel_height":16,"padding":-1})" },
		{ "bad_ranges.json", R"({"pixel_height":16,"ranges":[[90,65]]})" },
		{ "bad_standin_str.json", R"({"pixel_height":16,"stand_in":"ab"})" },
		{ "bad_key.json", R"({"pixel_height":16,"typo_field":1})" },
		{ "bad_height.json", R"({"pixel_height":-4})" },
		{ "height_zero.json", R"({"pixel_height":0})" },
		{ "height_high.json", R"({"pixel_height":513})" },
		{ "padding_zero.json", R"({"pixel_height":16,"padding":0})" },
		{ "padding_high.json", R"({"pixel_height":16,"padding":65})" },
		{ "range_arity.json", R"({"pixel_height":16,"ranges":[[65]]})" },
		{ "standin_neg.json", R"({"pixel_height":16,"stand_in":-1})" },
		{ "standin_empty.json", R"({"pixel_height":16,"stand_in":""})" },
		{ "standin_surrogate.json", R"({"pixel_height":16,"stand_in":55296})" },
		{ "non_bmp_char.json", "{\"pixel_height\":16,\"characters\":\"\xF0\x9F\x98\x80\"}" },
		{ "non_bmp_standin.json", "{\"pixel_height\":16,\"stand_in\":\"\xF0\x9F\x98\x80\"}" },
		{ "dup_key.json", R"({"pixel_height":16,"pixel_height":20})" },
	};
	for (const ValidationCase& test_case : invalid_cases)
	{
		CAPTURE(test_case.name);
		temp.write_file(test_case.name, test_case.json);
		const std::string stem = std::filesystem::path(test_case.name).stem().string();
		CHECK_THROWS_AS(
			read_truetype_font_definition(temp.dir_string(), stem),
			std::runtime_error);
	}
}

TEST_CASE("read_truetype_font_definition propagates out-of-range integer stand_in and rejects ill-formed UTF-8")
{
	TempDirectory temp("labrador_ttf_loader_tests");
	temp.write_file("bad_standin.json", R"({
		"pixel_height": 20,
		"stand_in": 70000
	})");
	CHECK_THROWS_WITH_AS(
		read_truetype_font_definition(temp.dir_string(), "bad_standin"),
		doctest::Contains("[0, 65535]"),
		std::runtime_error);

	temp.write_file("bad_utf8.json", "{\"pixel_height\":20,\"characters\":\"\xFF\"}");
	CHECK_THROWS_WITH_AS(
		read_truetype_font_definition(temp.dir_string(), "bad_utf8"),
		doctest::Contains("Invalid encoding in string"),
		std::runtime_error);

	temp.write_file("empty_ranges.json", R"({"pixel_height":20,"ranges":[]})");
	CHECK_THROWS_WITH_AS(
		read_truetype_font_definition(temp.dir_string(), "empty_ranges"),
		doctest::Contains("at least one code point"),
		std::runtime_error);

	temp.write_file("surrogate_range.json", R"({"pixel_height":20,"ranges":[[55290,57350]]})");
	CHECK_THROWS_WITH_AS(
		read_truetype_font_definition(temp.dir_string(), "surrogate_range"),
		doctest::Contains("surrogates"),
		std::runtime_error);

	temp.write_file("surrogate_endpoint.json", R"({"pixel_height":20,"ranges":[[55296,55296]]})");
	CHECK_THROWS_WITH_AS(
		read_truetype_font_definition(temp.dir_string(), "surrogate_endpoint"),
		doctest::Contains("surrogates"),
		std::runtime_error);

	temp.write_file("bad_standin_type.json", R"({"pixel_height":20,"stand_in":true})");
	CHECK_THROWS_WITH_AS(
		read_truetype_font_definition(temp.dir_string(), "bad_standin_type"),
		doctest::Contains("integer code point in [0, 65535] or a single-character UTF-8 string"),
		std::runtime_error);
}

#ifdef LABRADOR_TEST_NULL_RENDER
TEST_CASE("ResourceLoader loads truetype_font manifest entries and reloads them on device restore")
{
	TempDirectory temp("labrador_ttf_loader_tests");
	std::filesystem::copy_file(
		path_from_utf8(std::string(LABRADOR_RENDER_TEST_CONTENT_DIR) + "test_font.ttf"),
		temp.path / "body.ttf",
		std::filesystem::copy_options::overwrite_existing);
	temp.write_file("body_20.json", R"({
		"file": "body.ttf",
		"pixel_height": 20
	})");

	RenderResources resources;
	Renderer renderer;
	renderer.create_device(nullptr, 320, 240, 1);
	renderer.set_resources(&resources);

	ResourceLoader loader(&resources, &renderer, nullptr, nullptr);
	AssetManifest manifest;
	manifest.source_path = "test_manifest.json";
	manifest.entries.push_back(AssetEntry{
		"truetype_font", temp.dir_string(), "body_20", false
	});

	loader.load_manifest(manifest);
	const FontHandle handle = resources.resolve_sprite_font("body_20");
	CHECK(resources.can_render(handle, "Hello"));
	CHECK(resources.measure_text(handle, "Hello").x > 0.0f);

	// Device loss empties textures; reload_device_resources re-bakes and refills.
	resources.release_device_resources();
	loader.reload_device_resources();
	CHECK(resources.resolve_sprite_font("body_20") == handle);
	CHECK(resources.can_render(handle, "Hello"));
}
#endif
