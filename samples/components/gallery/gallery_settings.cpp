#include "samples/components/gallery/gallery_settings.h"

#include "engine/app/content_root.h"
#include "engine/assets/json.h"
#include "engine/core/file_path.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <string_view>

using namespace labrador;

namespace components
{
	namespace
	{
		constexpr std::array<std::string_view, 4> allowed_keys = {
			"difficulty",
			"music_volume",
			"effects_volume",
			"player_name"
		};

		constexpr std::int64_t max_difficulty_index = 2;
		constexpr std::int64_t min_volume = 0;
		constexpr std::int64_t max_volume = 100;
	}

	std::string serialize_gallery_settings(const GallerySettings& settings)
	{
		JsonWriter writer(true);
		writer.begin_object();
		writer.key("difficulty");
		writer.uinteger(static_cast<std::uint64_t>(settings.difficulty_index));
		writer.key("music_volume");
		writer.integer(static_cast<std::int64_t>(settings.music_volume));
		writer.key("effects_volume");
		writer.integer(static_cast<std::int64_t>(settings.effects_volume));
		writer.key("player_name");
		writer.string(settings.player_name);
		writer.end_object();
		return writer.finish();
	}

	GallerySettings parse_gallery_settings(std::string_view json,
		std::string_view source_name)
	{
		const JsonDocument document = parse_json(json, std::string(source_name));
		const JsonValue root = document.root();
		root.reject_unknown_keys(allowed_keys);

		GallerySettings settings;
		const std::int64_t difficulty = std::clamp<std::int64_t>(
			root.integer64_or("difficulty", static_cast<std::int64_t>(settings.difficulty_index)),
			0, max_difficulty_index);
		settings.difficulty_index = static_cast<std::size_t>(difficulty);
		settings.music_volume = static_cast<int>(std::clamp<std::int64_t>(
			root.integer64_or("music_volume", settings.music_volume),
			min_volume, max_volume));
		settings.effects_volume = static_cast<int>(std::clamp<std::int64_t>(
			root.integer64_or("effects_volume", settings.effects_volume),
			min_volume, max_volume));
		settings.player_name = root.string_or("player_name", settings.player_name);
		return settings;
	}

	std::string gallery_settings_path()
	{
		return user_save_directory("LabradorComponentsGallery") + "settings.json";
	}

	void save_gallery_settings(const char* path, const GallerySettings& settings)
	{
		write_json_file(path, serialize_gallery_settings(settings));
	}

	std::optional<GallerySettings> load_gallery_settings(const char* path)
	{
		if (path == nullptr || path[0] == '\0')
		{
			return std::nullopt;
		}
		if (!std::filesystem::exists(path_from_utf8(path)))
		{
			return std::nullopt;
		}
		const JsonDocument document = read_json_file(path);
		const JsonValue root = document.root();
		root.reject_unknown_keys(allowed_keys);

		GallerySettings settings;
		const std::int64_t difficulty = std::clamp<std::int64_t>(
			root.integer64_or("difficulty", static_cast<std::int64_t>(settings.difficulty_index)),
			0, max_difficulty_index);
		settings.difficulty_index = static_cast<std::size_t>(difficulty);
		settings.music_volume = static_cast<int>(std::clamp<std::int64_t>(
			root.integer64_or("music_volume", settings.music_volume),
			min_volume, max_volume));
		settings.effects_volume = static_cast<int>(std::clamp<std::int64_t>(
			root.integer64_or("effects_volume", settings.effects_volume),
			min_volume, max_volume));
		settings.player_name = root.string_or("player_name", settings.player_name);
		return settings;
	}
}
