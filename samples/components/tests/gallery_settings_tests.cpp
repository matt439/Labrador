#include <doctest/doctest.h>

#include "samples/components/gallery/gallery_settings.h"

#include "engine/core/file_path.h"

#include <atomic>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

using components::GallerySettings;

namespace
{
	struct TempSettingsFile
	{
		std::filesystem::path path;
		std::string utf8;

		explicit TempSettingsFile(const char* label)
		{
			static std::atomic<int> counter{ 0 };
			this->path = std::filesystem::temp_directory_path() /
				("labrador_gallery_settings_test_" + std::string(label) + "_" +
					std::to_string(++counter) + ".json");
			std::error_code error;
			std::filesystem::remove(this->path, error);
			this->utf8 = labrador::path_to_utf8(this->path);
		}

		~TempSettingsFile()
		{
			std::error_code error;
			std::filesystem::remove(this->path, error);
		}

		TempSettingsFile(const TempSettingsFile&) = delete;
		TempSettingsFile& operator=(const TempSettingsFile&) = delete;
	};
}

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

	const GallerySettings neg_diff = components::parse_gallery_settings(
		R"({"difficulty": -5})");
	CHECK(neg_diff.difficulty_index == 0);
}

TEST_CASE("gallery settings reject unknown keys, malformed JSON, non-objects, and wrong types")
{
	CHECK_THROWS_AS(
		components::parse_gallery_settings(R"({"unexpected": true})"),
		std::runtime_error);
	CHECK_THROWS_AS(
		components::parse_gallery_settings("{bad json"),
		std::runtime_error);
	CHECK_THROWS_AS(
		components::parse_gallery_settings("[]"),
		std::runtime_error);
	CHECK_THROWS_AS(
		components::parse_gallery_settings(R"({"difficulty": "hard"})"),
		std::runtime_error);
	CHECK_THROWS_AS(
		components::parse_gallery_settings(R"({"player_name": 42})"),
		std::runtime_error);
}

TEST_CASE("gallery settings save and load from disk and return nullopt when absent")
{
	CHECK_FALSE(components::load_gallery_settings(nullptr).has_value());
	CHECK_FALSE(components::load_gallery_settings("").has_value());

	const TempSettingsFile temp("roundtrip");
	CHECK_FALSE(components::load_gallery_settings(temp.utf8.c_str()).has_value());

	GallerySettings original;
	original.difficulty_index = 0;
	original.music_volume = 40;
	original.effects_volume = 60;
	original.player_name = "Grace";

	components::save_gallery_settings(temp.utf8.c_str(), original);
	const std::optional<GallerySettings> loaded =
		components::load_gallery_settings(temp.utf8.c_str());

	REQUIRE(loaded.has_value());
	CHECK(loaded->difficulty_index == 0);
	CHECK(loaded->music_volume == 40);
	CHECK(loaded->effects_volume == 60);
	CHECK(loaded->player_name == "Grace");
}
