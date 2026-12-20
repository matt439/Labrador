#include <doctest/doctest.h>

#include "engine/assets/asset_manifest.h"
#include "engine/assets/resource_loader.h"
#include "engine/assets/truetype_font_loader.h"
#include "engine/core/file_path.h"
#include "engine/render/render_resources.h"
#include "engine/render/renderer.h"

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

using namespace labrador;

namespace
{
	struct TempDirectory
	{
		std::filesystem::path path;

		explicit TempDirectory(const std::string& name)
			: path(std::filesystem::temp_directory_path() / name)
		{
			std::error_code ec;
			std::filesystem::remove_all(this->path, ec);
			std::filesystem::create_directories(this->path);
		}

		~TempDirectory()
		{
			std::error_code ec;
			std::filesystem::remove_all(this->path, ec);
		}

		std::string dir_string() const
		{
			std::string s = this->path.generic_string();
			if (!s.empty() && s.back() != '/')
			{
				s.push_back('/');
			}
			return s;
		}

		void write_file(const std::string& filename, const std::string& text) const
		{
			std::ofstream out(this->path / filename, std::ios::binary);
			out << text;
		}
	};
}

TEST_CASE("read_truetype_font_definition parses defaults, custom options, and rejects unknown keys")
{
	TempDirectory temp("labrador_ttf_def_tests");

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
	CHECK(custom.options.ranges[1].last == U'Z');
	REQUIRE(custom.options.extra_codepoints.size() == 2);

	temp.write_file("bad_key.json", R"({
		"pixel_height": 16,
		"typo_field": 1
	})");
	CHECK_THROWS_AS(
		read_truetype_font_definition(temp.dir_string(), "bad_key"),
		std::runtime_error);

	temp.write_file("bad_height.json", R"({
		"pixel_height": -4
	})");
	CHECK_THROWS_AS(
		read_truetype_font_definition(temp.dir_string(), "bad_height"),
		std::runtime_error);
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
		doctest::Contains("ill-formed UTF-8"),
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

	Renderer renderer;
	renderer.create_device(nullptr, 320, 240, 1);
	RenderResources resources;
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
