#include <doctest/doctest.h>

#include "engine/assets/asset_manifest.h"
#include "engine/assets/resource_loader.h"
#include "engine/audio/audio_device.h"
#include "engine/audio/audio_resources.h"
#include "engine/audio/music_stream.h"

#include <stdexcept>
#include <string>

using namespace labrador;

TEST_CASE("ResourceLoader loads music manifest entries, handles optional fallback, and skips GPU reload")
{
	AudioDevice device;
	AudioResources audio;
	ResourceLoader loader(nullptr, nullptr, &audio, &device);

	AssetManifest manifest;
	manifest.source_path = "music_manifest.json";
	manifest.entries.push_back(AssetEntry{
		"music", LABRADOR_AUDIO_TEST_CONTENT_DIR, "tone", false
	});
	manifest.entries.push_back(AssetEntry{
		"music", LABRADOR_AUDIO_TEST_CONTENT_DIR, "missing_optional", true
	});

	loader.load_manifest(manifest);

	MusicStream* loaded = audio.music("tone");
	REQUIRE(loaded != nullptr);
	CHECK(loaded->audible());

	MusicStream* optional_missing = audio.music("missing_optional");
	REQUIRE(optional_missing != nullptr);
	CHECK_FALSE(optional_missing->audible());

	// reload_device_resources leaves audio streams untouched (same pointer).
	loader.reload_device_resources();
	CHECK(audio.music("tone") == loaded);

	// Required missing music throws std::out_of_range.
	AssetManifest missing_required;
	missing_required.source_path = "missing_music.json";
	missing_required.entries.push_back(AssetEntry{
		"music", LABRADOR_AUDIO_TEST_CONTENT_DIR, "does_not_exist", false
	});
	CHECK_THROWS_AS(loader.load_manifest(missing_required), std::out_of_range);
}
