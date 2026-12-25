#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include "engine/assets/asset_manifest_loader.h"
#include "engine/assets/sound_bank_loader.h"
#include "samples/audio/sound_board.h"
#if defined(LABRADOR_AUDIO_SAMPLE_NULL)
#include "engine/audio/null/recording.h"
#endif
#if defined(LABRADOR_AUDIO_SAMPLE_NULL) || defined(LABRADOR_AUDIO_SAMPLE_WEBAUDIO)
#include "engine/app/content_root.h"
#include "engine/assets/resource_loader.h"
#include "engine/audio/audio_resources.h"
#endif

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace labrador;
using namespace audio;

namespace
{
	SoundBankDefinition sample_definition()
	{
		return read_sound_bank_definition(
			LABRADOR_AUDIO_SAMPLE_CONTENT "/sounds/tones.json");
	}

	AssetEntry entry_of(const char* kind, const char* name, bool optional)
	{
		AssetEntry entry;
		entry.kind = kind;
		entry.directory = "./";
		entry.name = name;
		entry.optional = optional;
		return entry;
	}
}

TEST_CASE("the audio example declares required content and the named loop")
{
	const AssetManifest manifest = read_asset_manifest(
		LABRADOR_AUDIO_SAMPLE_CONTENT "/manifest.json");
	bool found = false;
	bool found_wav = false;
	bool found_music = false;
	for (const AssetEntry& entry : manifest.entries)
	{
		if (entry.kind == "sound_bank")
		{
			CHECK(entry.name == "tones");
			CHECK(entry.directory == "./sounds/");
			CHECK_FALSE(entry.optional);
			found = true;
		}
		if (entry.kind == "wave")
		{
			CHECK(entry.name == "ping_wav");
			CHECK(entry.directory == "./waves/");
			CHECK_FALSE(entry.optional);
			found_wav = true;
		}
		if (entry.kind == "music")
		{
			CHECK(entry.name == "loop");
			CHECK(entry.directory == "./music/");
			CHECK_FALSE(entry.optional);
			found_music = true;
		}
	}
	CHECK(found);
	CHECK(found_wav);
	CHECK(found_music);
	const SoundBankDefinition definition = sample_definition();
	const std::vector<std::string> waves{ "ping", "chime", "drone" };
	CHECK(definition.waves == waves);
	REQUIRE(definition.effects.size() == 1);
	CHECK(definition.effects[0].name == "drone_loop");
	CHECK(definition.effects[0].wave == "drone");
}

TEST_CASE("the audio example refuses the missing-content substitute")
{
	std::unique_ptr<SoundBank> silent = SoundBank::silent();
	CHECK_THROWS_AS(SoundBoard(silent.get()), std::runtime_error);
	CHECK_THROWS_AS(SoundBoard(nullptr), std::runtime_error);
}

TEST_CASE("the audio entries are the manifest's sound banks and WAVs, in order, under its path")
{
	AssetManifest manifest;
	manifest.source_path = "content/manifest.json";
	manifest.entries.push_back(entry_of("sprite_font", "font", false));
	manifest.entries.push_back(entry_of("sound_bank", "tones", false));
	manifest.entries.push_back(entry_of("texture", "panel", false));
	manifest.entries.push_back(entry_of("sound_bank", "music", true));
	manifest.entries.push_back(entry_of("wave", "ping_wav", false));
	manifest.entries.push_back(entry_of("music", "loop", false));

	const AssetManifest audio_manifest = audio_entries(manifest);
	CHECK(audio_manifest.source_path == "content/manifest.json");
	REQUIRE(audio_manifest.entries.size() == 4);
	CHECK(audio_manifest.entries[0].name == "tones");
	CHECK_FALSE(audio_manifest.entries[0].optional);
	CHECK(audio_manifest.entries[1].name == "music");
	CHECK(audio_manifest.entries[1].optional);
	CHECK(audio_manifest.entries[2].name == "ping_wav");
	CHECK(audio_manifest.entries[2].kind == "wave");
	CHECK_FALSE(audio_manifest.entries[2].optional);
	CHECK(audio_manifest.entries[3].name == "loop");
	CHECK(audio_manifest.entries[3].kind == "music");
	CHECK_FALSE(audio_manifest.entries[3].optional);

	// The sample's own manifest has its font beside the XWB bank, WAV and Ogg music.
	const AssetManifest sample = audio_entries(read_asset_manifest(
		LABRADOR_AUDIO_SAMPLE_CONTENT "/manifest.json"));
	REQUIRE(sample.entries.size() == 3);
	CHECK(sample.entries[0].name == "tones");
	CHECK(sample.entries[1].name == "ping_wav");
	CHECK(sample.entries[2].name == "loop");
}

#if defined(LABRADOR_AUDIO_SAMPLE_NULL) || defined(LABRADOR_AUDIO_SAMPLE_WEBAUDIO)
TEST_CASE("the sample loads its WAV as a same-name wave and retained effect beside XWB")
{
	AudioDevice device;
	AudioResources resources;
	ResourceLoader loader(nullptr, nullptr, &resources, &device);
	loader.load_manifest(audio_entries(anchored_to_source(read_asset_manifest(
		LABRADOR_AUDIO_SAMPLE_CONTENT "/manifest.json"))));
	SoundBank* wav = resources.sound_bank("ping_wav");
	REQUIRE(wav->audible());
	const SoundBank::WaveHandle wave = wav->resolve_wave("ping_wav");
	const SoundBank::EffectHandle effect = wav->resolve_effect("ping_wav");
	wav->play_wave(wave, 0.4f, 0.25f, -0.5f);
	wav->play_effect(effect, true, 0.2f);
	CHECK(wav->effect_state(effect) == SoundState::playing);
	wav->pause_effect(effect);
	CHECK(wav->effect_state(effect) == SoundState::paused);
	wav->resume_effect(effect);
	CHECK(wav->effect_state(effect) == SoundState::playing);
	wav->stop_effect(effect, true);
	CHECK(wav->effect_state(effect) == SoundState::stopped);
	loader.reload_device_resources();
	CHECK(resources.sound_bank("ping_wav") == wav);
#if defined(LABRADOR_AUDIO_SAMPLE_NULL)
	const std::vector<RecordedSound>& calls = recorded_sounds(device);
	REQUIRE(calls.size() == 5);
	CHECK(calls[0].call == SoundCall::play_wave);
	CHECK(calls[0].volume == 0.4f);
	CHECK(calls[0].pitch == 0.25f);
	CHECK(calls[0].pan == -0.5f);
	CHECK(calls[1].call == SoundCall::play_voice);
	CHECK(calls[1].loop);
	CHECK(calls[2].call == SoundCall::pause_voice);
	CHECK(calls[3].call == SoundCall::resume_voice);
	CHECK(calls[4].call == SoundCall::stop_voice);
	CHECK(calls[4].immediate);
#endif
}
#endif

#if defined(LABRADOR_AUDIO_SAMPLE_NULL)
TEST_CASE("the sample loads its streamed Ogg music and binds a music sound group")
{
	AudioDevice device;
	AudioResources resources;
	ResourceLoader loader(nullptr, nullptr, &resources, &device);
	loader.load_manifest(audio_entries(anchored_to_source(read_asset_manifest(
		LABRADOR_AUDIO_SAMPLE_CONTENT "/manifest.json"))));
	MusicStream* music = resources.music("loop");
	REQUIRE(music != nullptr);
	CHECK(music->audible());
	const SoundGroupHandle group = resources.add_sound_group("music");
	music->set_group(group);
	music->play(true, 0.3f);
	CHECK(music->state() == SoundState::playing);
	CHECK(music->is_looping());
	resources.set_group_volume(group, 0.5f);
	music->pause();
	CHECK(music->state() == SoundState::paused);
	music->resume();
	CHECK(music->state() == SoundState::playing);
	music->stop();
	CHECK(music->state() == SoundState::stopped);
}

TEST_CASE("the sample routes one-shots and keeps its loop pause separate from stop")
{
	AudioDevice device;
	const SoundBankDefinition definition = sample_definition();
	const AudioDevice::WaveBankHandle handle = device.open_wave_bank(
		"unused/", "tones", definition.waves);
	std::unique_ptr<SoundBank> bank = build_sound_bank(&device, handle, definition);
	SoundBoard board(bank.get());
	board.toggle_pause();
	CHECK(board.loop_state() == SoundState::stopped);
	CHECK(recorded_sounds(device).empty());
	board.play_ping();
	board.play_chime();
	board.start_loop();
	const std::vector<RecordedSound>& sounds = recorded_sounds(device);
	REQUIRE(sounds.size() == 3);
	CHECK(sounds[0].call == SoundCall::play_wave);
	CHECK(sounds[0].bank == handle);
	CHECK(sounds[0].wave == 0);
	CHECK(sounds[1].wave == 1);
	CHECK(sounds[2].call == SoundCall::play_voice);
	CHECK(sounds[2].loop);
	CHECK(board.loop_state() == SoundState::playing);
	board.toggle_pause();
	CHECK(board.loop_state() == SoundState::paused);
	board.toggle_pause();
	CHECK(board.loop_state() == SoundState::playing);
	board.stop_loop();
	CHECK(board.loop_state() == SoundState::stopped);
	CHECK(recorded_sounds(device).back().immediate);
}

TEST_CASE("sample levels affect the persistent voice and the next one-shot")
{
	AudioDevice device;
	const SoundBankDefinition definition = sample_definition();
	const AudioDevice::WaveBankHandle handle = device.open_wave_bank(
		"unused/", "tones", definition.waves);
	std::unique_ptr<SoundBank> bank = build_sound_bank(&device, handle, definition);
	{
		SoundBoard board(bank.get());
		board.start_loop();
		board.set_volume(2.0f);
		board.set_pan(-2.0f);
		board.set_pitch(0.5f);
		board.play_chime();
		CHECK(board.volume() == 1.0f);
		CHECK(board.pan() == -1.0f);
		const std::vector<RecordedSound>& sounds = recorded_sounds(device);
		REQUIRE(sounds.size() == 5);
		CHECK(sounds[1].call == SoundCall::set_voice_volume);
		CHECK(sounds[1].volume == 1.0f);
		CHECK(sounds[2].call == SoundCall::set_voice_pan);
		CHECK(sounds[2].pan == -1.0f);
		CHECK(sounds[3].call == SoundCall::set_voice_pitch);
		CHECK(sounds[3].pitch == 0.5f);
		CHECK(sounds[4].call == SoundCall::play_wave);
		CHECK(sounds[4].wave == 1);
		CHECK(sounds[4].volume == 1.0f);
		CHECK(sounds[4].pan == -1.0f);
		CHECK(sounds[4].pitch == 0.5f);
	}
	CHECK(recorded_sounds(device).back().call == SoundCall::stop_voice);
	CHECK(recorded_sounds(device).back().immediate);
}
#endif

#if defined(LABRADOR_AUDIO_SAMPLE_WEBAUDIO)
// The browser build's stand-in for --smoke-test, which a page cannot be given.
// The same steps smoke_test.cpp takes on Windows: the packaged manifest's
// required bank, loaded through the engine's loader and the Web Audio backend,
// both one-shots, and the drone through play, pause, resume and stop. Under
// Node the backend has no AudioContext, so this proves the bank is read and the
// sample is told what it would be told in a page, and nothing about a speaker.
TEST_CASE("the sample's bank loads through Web Audio and its drone keeps its states")
{
	AudioDevice device;
	AudioResources resources;
	ResourceLoader loader(nullptr, nullptr, &resources, &device);
	const AssetManifest manifest = anchored_to_source(read_asset_manifest(
		LABRADOR_AUDIO_SAMPLE_CONTENT "/manifest.json"));
	AssetManifest audio_manifest = audio_entries(manifest);
	REQUIRE(audio_manifest.entries.size() == 3);
	loader.load_manifest(std::move(audio_manifest));

	SoundBank* bank = resources.sound_bank("tones");
	REQUIRE(bank != nullptr);
	CHECK(bank->audible());
	SoundBoard board(bank);
	CHECK_NOTHROW(board.play_ping());
	CHECK_NOTHROW(board.play_chime());
	board.start_loop();
	CHECK(board.loop_state() == SoundState::playing);
	CHECK(board.is_looping());
	board.set_volume(0.25f);
	board.set_pan(-0.5f);
	board.set_pitch(0.25f);
	device.update();
	board.toggle_pause();
	CHECK(board.loop_state() == SoundState::paused);
	board.toggle_pause();
	CHECK(board.loop_state() == SoundState::playing);
	board.stop_loop();
	CHECK(board.loop_state() == SoundState::stopped);

	MusicStream* music = resources.music("loop");
	REQUIRE(music != nullptr);
	CHECK(music->audible());
	const SoundGroupHandle music_group = resources.add_sound_group("music");
	music->set_group(music_group);
	music->play(true, 0.3f);
	CHECK(music->state() == SoundState::playing);
	CHECK(music->is_looping());
	resources.set_group_volume(music_group, 0.5f);
	music->pause();
	CHECK(music->state() == SoundState::paused);
	music->resume();
	CHECK(music->state() == SoundState::playing);
	music->stop();
	CHECK(music->state() == SoundState::stopped);
}
#endif
