#include <doctest/doctest.h>

#include "samples/components/gallery/gallery_settings.h"

#include "engine/core/file_path.h"

#include <filesystem>
#include <stdexcept>
#include <string>

using components::GallerySettings;

TEST_CASE("gallery settings round-trip through JsonWriter and parse_json")
{
	GallerySettings original;
	original.difficulty_index = 2;
	original.music_volume = 35;
	original.effects_volume = 80;
	original.player_name = "Ada";

	const std::string json = components::serialize_gallery_settings(original);
	const GallerySettings parsed = components::parse_gallery_settings(json);

	CHECK(parsed.difficulty_index == 2);
	CHECK(parsed.music_volume == 35);
	CHECK(parsed.effects_volume == 80);
	CHECK(parsed.player_name == "Ada");
}

TEST_CASE("gallery settings use defaults for omitted keys and clamp ranges")
{
	const GallerySettings empty = components::parse_gallery_settings("{}");
	CHECK(empty.difficulty_index == 1);
	CHECK(empty.music_volume == 70);
	CHECK(empty.effects_volume == 100);
	CHECK(empty.player_name == "Player");

	const GallerySettings clamped = components::parse_gallery_settings(
		R"({"difficulty": 99, "music_volume": -10, "effects_volume": 250})");
	CHECK(clamped.difficulty_index == 2);
	CHECK(clamped.music_volume == 0);
	CHECK(clamped.effects_volume == 100);
}

TEST_CASE("gallery settings reject unknown keys")
{
	CHECK_THROWS_AS(
		components::parse_gallery_settings(R"({"unexpected": true})"),
		std::runtime_error);
}

TEST_CASE("gallery settings save and load from disk and return nullopt when absent")
{
	const std::filesystem::path temp_path =
		std::filesystem::temp_directory_path() / "labrador_gallery_settings_test.json";
	std::error_code error;
	std::filesystem::remove(temp_path, error);

	const std::string utf8_path = labrador::path_to_utf8(temp_path);
	CHECK_FALSE(components::load_gallery_settings(utf8_path.c_str()).has_value());

	GallerySettings original;
	original.difficulty_index = 0;
	original.music_volume = 40;
	original.effects_volume = 60;
	original.player_name = "Grace";

	components::save_gallery_settings(utf8_path.c_str(), original);
	const std::optional<GallerySettings> loaded =
		components::load_gallery_settings(utf8_path.c_str());
	std::filesystem::remove(temp_path, error);

	REQUIRE(loaded.has_value());
	CHECK(loaded->difficulty_index == 0);
	CHECK(loaded->music_volume == 40);
	CHECK(loaded->effects_volume == 60);
	CHECK(loaded->player_name == "Grace");
}
