#include <doctest/doctest.h>

#include "engine/assets/asset_manifest.h"
#include "engine/assets/resource_loader.h"
#include "engine/audio/audio_device.h"
#include "engine/audio/audio_resources.h"
#include "engine/audio/music_stream.h"
#include "tests/diagnostic_capture.h"
#include "tests/scratch_file.h"

#include <filesystem>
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

	// Corrupt .ogg: required throws; optional substitutes silent() with diagnostic.
	const labrador_tests::ScratchFile bad_ogg("corrupt_music.ogg", "not an ogg");
	const std::filesystem::path bad_path(bad_ogg.path());
	const std::string bad_dir = bad_path.parent_path().string();
	const std::string bad_stem = bad_path.stem().string();
	AssetManifest corrupt_required;
	corrupt_required.source_path = "corrupt_req.json";
	corrupt_required.entries.push_back(AssetEntry{ "music", bad_dir, bad_stem, false });
	CHECK_THROWS_AS(loader.load_manifest(corrupt_required), std::runtime_error);

	labrador_tests::DiagnosticCapture diagnostics;
	AssetManifest corrupt_optional;
	corrupt_optional.source_path = "corrupt_opt.json";
	corrupt_optional.entries.push_back(AssetEntry{ "music", bad_dir, bad_stem, true });
	loader.load_manifest(corrupt_optional);
	CHECK_FALSE(audio.music(bad_stem)->audible());
	CHECK_FALSE(diagnostics.messages().empty());
}
