#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace components
{
	struct GallerySettings
	{
		std::size_t difficulty_index = 1;
		int music_volume = 70;
		int effects_volume = 100;
		std::string player_name = "Player";
	};

	std::string serialize_gallery_settings(const GallerySettings& settings);
	GallerySettings parse_gallery_settings(std::string_view json,
		std::string_view source_name = "settings.json");

	std::string gallery_settings_path();
	void save_gallery_settings(const char* path, const GallerySettings& settings);
	std::optional<GallerySettings> load_gallery_settings(const char* path);
}
