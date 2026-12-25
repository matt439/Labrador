#include <doctest/doctest.h>

#include "engine/assets/sound_bank_loader.h"
#include "engine/audio/audio_device.h"
#include "engine/audio/audio_resources.h"
#include "engine/audio/null/recording.h"
#include "engine/audio/sound_bank.h"

#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

using namespace labrador;

// Commands a content-backed bank sends through the null audio seam.
//
// SoundBank's effect verbs and its level clamp have no observable result
// without a device behind them, and the platform devices need an audio API
// and an endpoint. engine/audio/null/ is the headless implementation that
// docs/design/PHILOSOPHY.md requires of a seam under "Tests and toolchain" ("a
// seam ships with its headless implementation, or it has not shipped"), and it
// records each call a bank makes, so these cases read what a bank sent rather
// than that it did not throw.
//
// COMPILED IN ONE CONFIGURATION, WHICH IS THE SAME RULE A CLIENT LIVES UNDER. A
// backend is chosen at build time, so a test that names one only compiles when
// that one is built: tests/audio/CMakeLists.txt adds this file when
// LABRADOR_AUDIO_BACKEND is null, exactly as tests/render/ adds its own
// null_tests.cpp. Other AudioTests sources follow their own backend and
// native Debug conditions in the same CMake file.
//
// WHAT IT DOES NOT ASSERT. Nothing here is about sound. There is no mixer or
// playback clock behind these calls, so a case cannot say that two
// waves overlapped or that one was louder in any physical sense.
// engine/audio/null/recording.h states the one place the model is deliberately
// weaker than SDL3/Web Audio's - a voice with no clock never finishes on its own - and
// asserting anything that depended on that would be asserting against this
// backend rather than against the seam.

namespace
{
	// A bank with three waves and two named effects, built the way the loader
	// builds one: open the container, create a voice per effect, hand both to
	// SoundBank. Nothing here reads a file, because a definition is a struct
	// before it is JSON and tests/assets/sound_bank_loader_tests.cpp is where
	// the parse is pinned.
	struct Fixture
	{
		AudioDevice device;
		AudioDevice::WaveBankHandle wave_bank;
		std::unique_ptr<SoundBank> bank;

		Fixture()
		{
			SoundBankDefinition definition;
			definition.source_path = "fixture.json";
			definition.waves = { "shot", "hit", "engine" };
			definition.effects = {
				SoundBankDefinition::Effect{ "engine_loop", "engine" },
				SoundBankDefinition::Effect{ "shot_loop", "shot" }
			};

			this->wave_bank = this->device.open_wave_bank("content/",
				"effects", definition.waves);
			this->bank = build_sound_bank(&this->device, this->wave_bank,
				definition);
		}
	};
}

TEST_CASE("a bank built over a device is audible, and audible is not audible")
{
	const Fixture fixture;

	// audible() is true and this configuration makes no noise whatever, which
	// is the distinction sound_bank.h spells out: is there content, and does
	// this build have an audio API, are two questions and only the first is a
	// property of a bank.
	CHECK(fixture.bank->audible());

	// A bank is the list of names it was handed, on this backend. There is no
	// container to read one out of, so this is what wave_index answers from.
	const std::vector<std::string> expected = { "shot", "hit", "engine" };
	CHECK(recorded_wave_names(fixture.device, fixture.wave_bank) == expected);
}

TEST_CASE("resolving keeps the promise a bank with no content cannot")
{
	const Fixture fixture;

	// The whole T6 guarantee of this class, executed. A misspelt wave throws at
	// load naming the wave; the correct spelling answers with the bank's own
	// index for it. sound_bank_tests.cpp asserts the other half - that a bank
	// with no content accepts both spellings and cannot tell them apart - and
	// the pair of them is the trade sound_bank.h states.
	CHECK(fixture.bank->resolve_wave("hit").index() == 1);
	CHECK_THROWS_AS(std::ignore = fixture.bank->resolve_wave("hti"),
		std::out_of_range);

	CHECK(fixture.bank->resolve_effect("engine_loop").valid());
	CHECK_THROWS_AS(std::ignore = fixture.bank->resolve_effect("engine_lop"),
		std::out_of_range);
}

TEST_CASE("a one-shot reaches the device as the wave the name resolved to")
{
	const Fixture fixture;
	const SoundBank::WaveHandle wave = fixture.bank->resolve_wave("engine");

	fixture.bank->play_wave(wave, 0.5f, 0.25f, -0.75f);

	const std::vector<RecordedSound>& played =
		recorded_sounds(fixture.device);
	REQUIRE(played.size() == 1);
	CHECK(played[0].call == SoundCall::play_wave);
	CHECK(played[0].bank == fixture.wave_bank);
	CHECK(played[0].wave == 2);
	CHECK(played[0].volume == doctest::Approx(0.5f));
	CHECK(played[0].pitch == doctest::Approx(0.25f));
	CHECK(played[0].pan == doctest::Approx(-0.75f));
}

TEST_CASE("the level clamp is engine arithmetic, and this is where it is read")
{
	const Fixture fixture;
	const SoundBank::WaveHandle wave = fixture.bank->resolve_wave("shot");
	const SoundBank::EffectHandle effect =
		fixture.bank->resolve_effect("engine_loop");

	// Every level a bank forwards is clamped, and this is where the clamp is
	// asserted. It sits ABOVE the seam, because folding a volume into [0,1]
	// and a pitch and a pan into [-1,1] is arithmetic engine/audio/ owns - the
	// same kind of engine-side decision as the glyph walk in render/font.h -
	// so the recorded call carries the clamped value whichever backend runs.
	fixture.bank->play_wave(wave, 500.0f, -12.0f, 9.0f);
	fixture.bank->play_effect(effect, false, -1.0f, 40.0f, -40.0f);
	fixture.bank->set_effect_volume(effect, 1000.0f);
	fixture.bank->set_effect_pitch(effect, -1000.0f);
	fixture.bank->set_effect_pan(effect, 1000.0f);

	const std::vector<RecordedSound>& played =
		recorded_sounds(fixture.device);
	REQUIRE(played.size() == 5);

	CHECK(played[0].volume == doctest::Approx(1.0f));
	CHECK(played[0].pitch == doctest::Approx(-1.0f));
	CHECK(played[0].pan == doctest::Approx(1.0f));

	CHECK(played[1].volume == doctest::Approx(0.0f));
	CHECK(played[1].pitch == doctest::Approx(1.0f));
	CHECK(played[1].pan == doctest::Approx(-1.0f));

	CHECK(played[2].volume == doctest::Approx(1.0f));
	CHECK(played[3].pitch == doctest::Approx(-1.0f));
	CHECK(played[4].pan == doctest::Approx(1.0f));
}

TEST_CASE("a NaN level is refused above the seam, and reaches no device")
{
	const Fixture fixture;
	const SoundBank::WaveHandle wave = fixture.bank->resolve_wave("shot");
	const SoundBank::EffectHandle effect =
		fixture.bank->resolve_effect("engine_loop");
	const float not_a_number = std::numeric_limits<float>::quiet_NaN();

	// clamp() returns a NaN unchanged, so the clamp alone would pass one to
	// the device: Web Audio throws on it in the frame and SDL3 audio would be
	// handed it as a level. Each call refuses it and names itself and the level.
	CHECK_THROWS_WITH_AS(fixture.bank->play_wave(wave, not_a_number),
		"SoundBank::play_wave: the volume is NaN.", std::invalid_argument);
	CHECK_THROWS_WITH_AS(fixture.bank->play_wave(wave, 1.0f, not_a_number),
		"SoundBank::play_wave: the pitch is NaN.", std::invalid_argument);
	CHECK_THROWS_WITH_AS(
		fixture.bank->play_wave(wave, 1.0f, 0.0f, not_a_number),
		"SoundBank::play_wave: the pan is NaN.", std::invalid_argument);
	CHECK_THROWS_WITH_AS(
		fixture.bank->play_effect(effect, false, not_a_number),
		"SoundBank::play_effect: the volume is NaN.", std::invalid_argument);
	CHECK_THROWS_WITH_AS(
		fixture.bank->play_effect(effect, false, 1.0f, not_a_number),
		"SoundBank::play_effect: the pitch is NaN.", std::invalid_argument);
	CHECK_THROWS_WITH_AS(
		fixture.bank->play_effect(effect, false, 1.0f, 0.0f, not_a_number),
		"SoundBank::play_effect: the pan is NaN.", std::invalid_argument);
	CHECK_THROWS_WITH_AS(
		fixture.bank->set_effect_volume(effect, not_a_number),
		"SoundBank::set_effect_volume: the volume is NaN.",
		std::invalid_argument);
	CHECK_THROWS_WITH_AS(
		fixture.bank->set_effect_pitch(effect, not_a_number),
		"SoundBank::set_effect_pitch: the pitch is NaN.",
		std::invalid_argument);
	CHECK_THROWS_WITH_AS(fixture.bank->set_effect_pan(effect, not_a_number),
		"SoundBank::set_effect_pan: the pan is NaN.", std::invalid_argument);
	CHECK(recorded_sounds(fixture.device).empty());

	// Above the handle check too, as the clamp is, so the refusal names the
	// level whatever the handle.
	CHECK_THROWS_AS(
		fixture.bank->play_wave(SoundBank::WaveHandle(), not_a_number),
		std::invalid_argument);

	// An infinity has a side, and folds like any other level.
	const float infinity = std::numeric_limits<float>::infinity();
	fixture.bank->play_wave(wave, infinity, -infinity, infinity);
	const std::vector<RecordedSound>& played =
		recorded_sounds(fixture.device);
	REQUIRE(played.size() == 1);
	CHECK(played[0].volume == doctest::Approx(1.0f));
	CHECK(played[0].pitch == doctest::Approx(-1.0f));
	CHECK(played[0].pan == doctest::Approx(1.0f));
}

TEST_CASE("each effect verb reaches the device as its own call")
{
	const Fixture fixture;
	const SoundBank::WaveHandle wave = fixture.bank->resolve_wave("shot");
	const SoundBank::EffectHandle effect =
		fixture.bank->resolve_effect("engine_loop");

	fixture.bank->play_wave(wave);
	fixture.bank->play_effect(effect, true, 0.5f, 0.1f, 0.2f);
	fixture.bank->stop_effect(effect);
	fixture.bank->stop_effect(effect, true);
	fixture.bank->pause_effect(effect);
	fixture.bank->resume_effect(effect);
	fixture.bank->set_effect_volume(effect, 0.25f);
	fixture.bank->set_effect_pitch(effect, 0.5f);
	fixture.bank->set_effect_pan(effect, 0.75f);

	// Each verb, in order, with the call it made rather than "it did not
	// throw".
	const std::vector<RecordedSound>& played =
		recorded_sounds(fixture.device);
	REQUIRE(played.size() == 9);
	CHECK(played[0].call == SoundCall::play_wave);
	CHECK(played[1].call == SoundCall::play_voice);
	CHECK(played[2].call == SoundCall::stop_voice);
	CHECK(played[3].call == SoundCall::stop_voice);
	CHECK(played[4].call == SoundCall::pause_voice);
	CHECK(played[5].call == SoundCall::resume_voice);
	CHECK(played[6].call == SoundCall::set_voice_volume);
	CHECK(played[7].call == SoundCall::set_voice_pitch);
	CHECK(played[8].call == SoundCall::set_voice_pan);

	// stop_effect's `immediate` is readable here, which is what makes it more
	// than provably inert: both spellings arrive, and they are different calls
	// rather than the same one twice.
	CHECK(played[2].immediate == false);
	CHECK(played[3].immediate == true);

	// And every one of them names the voice the effect resolved to, which is
	// what makes the forwarding checkable at all: an effect handle is an index
	// into the bank's own table and a voice handle is an index into the
	// device's, and this is what tells you they line up.
	for (size_t index = 2; index < played.size(); ++index)
	{
		CAPTURE(index);
		CHECK(played[index].voice == played[1].voice);
	}
	CHECK(played[1].wave == 2);
}

TEST_CASE("an effect is a voice that persists, and the state says so")
{
	const Fixture fixture;
	const SoundBank::EffectHandle effect =
		fixture.bank->resolve_effect("engine_loop");

	CHECK(fixture.bank->effect_state(effect) == SoundState::stopped);
	CHECK(fixture.bank->is_effect_looping(effect) == false);

	fixture.bank->play_effect(effect, true);
	CHECK(fixture.bank->effect_state(effect) == SoundState::playing);
	CHECK(fixture.bank->is_effect_looping(effect));

	fixture.bank->pause_effect(effect);
	CHECK(fixture.bank->effect_state(effect) == SoundState::paused);

	fixture.bank->resume_effect(effect);
	CHECK(fixture.bank->effect_state(effect) == SoundState::playing);

	// NOT immediate, AND THE ANSWER IS DELIBERATELY THE SURPRISING ONE. Asking
	// a looping voice to stop without insisting leaves the current pass playing
	// and clears the loop, which is Labrador's AudioDevice contract rather than
	// a simplification - engine/audio/null/audio_device.cpp says so
	// where it does it. A model that tidied this up would disagree with the
	// backend it stands in for, which is worse than having no model.
	fixture.bank->stop_effect(effect);
	CHECK(fixture.bank->effect_state(effect) == SoundState::playing);
	CHECK(fixture.bank->is_effect_looping(effect) == false);

	fixture.bank->stop_effect(effect, true);
	CHECK(fixture.bank->effect_state(effect) == SoundState::stopped);
}

TEST_CASE("playing a paused or playing effect keeps its loop under the AudioDevice contract")
{
	const Fixture fixture;
	const SoundBank::EffectHandle effect =
		fixture.bank->resolve_effect("engine_loop");

	// Only a stopped voice takes the loop it is asked for. A paused one
	// resumes as it was and a playing one is left alone, which is what
	// SDL3 and Web Audio answer, so a test here cannot pass on a loop
	// flag a real backend would not report.
	SUBCASE("paused without a loop, asked to loop")
	{
		fixture.bank->play_effect(effect, false);
		fixture.bank->pause_effect(effect);
		fixture.bank->play_effect(effect, true);
		CHECK(fixture.bank->effect_state(effect) == SoundState::playing);
		CHECK_FALSE(fixture.bank->is_effect_looping(effect));
	}

	SUBCASE("paused while looping, asked not to")
	{
		fixture.bank->play_effect(effect, true);
		fixture.bank->pause_effect(effect);
		fixture.bank->play_effect(effect, false);
		CHECK(fixture.bank->effect_state(effect) == SoundState::playing);
		CHECK(fixture.bank->is_effect_looping(effect));
	}

	SUBCASE("playing without a loop, asked to loop")
	{
		fixture.bank->play_effect(effect, false);
		fixture.bank->play_effect(effect, true);
		CHECK(fixture.bank->effect_state(effect) == SoundState::playing);
		CHECK_FALSE(fixture.bank->is_effect_looping(effect));
	}

	SUBCASE("stopped, asked to loop")
	{
		fixture.bank->play_effect(effect, false);
		fixture.bank->stop_effect(effect, true);
		fixture.bank->play_effect(effect, true);
		CHECK(fixture.bank->effect_state(effect) == SoundState::playing);
		CHECK(fixture.bank->is_effect_looping(effect));
	}

	// Every call is recorded with the loop it asked for, whichever branch
	// it took: the recording is what the seam was told.
	const std::vector<RecordedSound>& played =
		recorded_sounds(fixture.device);
	REQUIRE_FALSE(played.empty());
	CHECK(played.back().call == SoundCall::play_voice);
}

TEST_CASE("a one-shot asked for while suspended is dropped, and checked first")
{
	Fixture fixture;
	const SoundBank::WaveHandle wave = fixture.bank->resolve_wave("hit");
	const SoundBank::EffectHandle effect =
		fixture.bank->resolve_effect("engine_loop");

	fixture.device.suspend();
	fixture.bank->play_wave(wave);
	fixture.bank->play_effect(effect, true);

	// A wave the bank does not hold still throws while suspended: the drop
	// is of a sound, not of the check.
	CHECK_THROWS_AS(fixture.device.play_wave(fixture.wave_bank, 3, 1.0f,
		0.0f, 0.0f), std::out_of_range);

	fixture.device.resume();
	fixture.bank->play_wave(wave);

	// The suspended one-shot is gone, not queued; the voice call was made
	// as at any other time, and the one-shot after resume() is heard.
	const std::vector<RecordedSound>& played =
		recorded_sounds(fixture.device);
	REQUIRE(played.size() == 2);
	CHECK(played[0].call == SoundCall::play_voice);
	CHECK(played[1].call == SoundCall::play_wave);
	CHECK(played[1].wave == 1);
	CHECK(fixture.bank->effect_state(effect) == SoundState::playing);
}

TEST_CASE("a wave index from a larger bank throws on a smaller one")
{
	Fixture fixture;
	AudioDevice& device = fixture.device;
	const AudioDevice::WaveBankHandle small =
		device.open_wave_bank("content/", "small", { "only" });

	// The same std::out_of_range on every backend: a handle resolved against
	// one bank and passed to another is a program bug, never silence.
	CHECK_THROWS_AS(device.play_wave(small, 2, 1.0f, 0.0f, 0.0f),
		std::out_of_range);
	CHECK_THROWS_AS(device.play_wave(small, -1, 1.0f, 0.0f, 0.0f),
		std::out_of_range);
	CHECK_THROWS_AS(std::ignore = device.create_voice(small, 1),
		std::out_of_range);
	CHECK(recorded_sounds(device).empty());
}

TEST_CASE("two effects over one bank are two voices")
{
	const Fixture fixture;
	const SoundBank::EffectHandle engine =
		fixture.bank->resolve_effect("engine_loop");
	const SoundBank::EffectHandle shot =
		fixture.bank->resolve_effect("shot_loop");

	fixture.bank->play_effect(engine, true);

	// What two silent banks cannot show: handles from different names are different things. Playing
	// one leaves the other alone, which is only assertable where a voice has a
	// state to be left alone in.
	CHECK(fixture.bank->effect_state(engine) == SoundState::playing);
	CHECK(fixture.bank->effect_state(shot) == SoundState::stopped);
}

TEST_CASE("a definition may name a wave the wave list did not")
{
	AudioDevice device;

	SoundBankDefinition definition;
	definition.source_path = "fixture.json";
	definition.waves = { "shot" };
	definition.effects = {
		SoundBankDefinition::Effect{ "engine_loop", "engine" }
	};

	// The loader adds an effect's wave to the list when the `waves` array did
	// not carry it, and this is what would break if it stopped: the seam is
	// asked for a wave nothing declared, answers -1, and build_sound_bank
	// refuses naming the definition and the wave. The parse that keeps this
	// from happening is pinned in tests/assets/sound_bank_loader_tests.cpp; the
	// throw underneath it is pinned here, because it needs a device.
	const AudioDevice::WaveBankHandle wave_bank =
		device.open_wave_bank("content/", "effects", definition.waves);
	CHECK_THROWS_AS(std::ignore = build_sound_bank(&device, wave_bank,
		definition), std::out_of_range);
	CHECK_THROWS_AS(std::ignore = build_sound_bank(nullptr, wave_bank,
		definition), std::invalid_argument);
}

TEST_CASE("close_wave_bank, destroy_voice, RAII ~SoundBank, unlocked, and clear_recorded_audio")
{
	AudioDevice device;
	CHECK(device.unlocked());

	const AudioDevice::WaveBankHandle bank =
		device.open_wave_bank("content/", "fx", { "ping", "boom" });
	const AudioDevice::VoiceHandle voice = device.create_voice(bank, 0);
	const AudioDevice::VoiceHandle second_voice = device.create_voice(bank, 1);

	device.play_wave(bank, 0, 1.0f, 0.0f, 0.0f);
	REQUIRE(recorded_sounds(device).size() == 1);
	clear_recorded_audio(device);
	CHECK(recorded_sounds(device).empty());

	device.play_voice(voice, true, 0.5f, 0.0f, 0.0f);
	CHECK(device.voice_state(voice) == SoundState::playing);
	device.destroy_voice(voice);
	device.destroy_voice(voice); // idempotent
	CHECK_THROWS_AS(device.voice_state(voice), std::out_of_range);
	CHECK_THROWS_AS(device.play_voice(voice, false, 1.0f, 0.0f, 0.0f),
		std::out_of_range);
	CHECK_THROWS_AS(device.destroy_voice(AudioDevice::VoiceHandle{}),
		std::out_of_range);

	device.play_voice(second_voice, true, 0.5f, 0.0f, 0.0f);
	device.close_wave_bank(bank);
	device.close_wave_bank(bank); // idempotent
	CHECK_THROWS_AS(device.wave_count(bank), std::out_of_range);
	CHECK_THROWS_AS(device.wave_index(bank, "ping"), std::out_of_range);
	CHECK_THROWS_AS(device.play_wave(bank, 0, 1.0f, 0.0f, 0.0f),
		std::out_of_range);
	CHECK_THROWS_AS(device.create_voice(bank, 0), std::out_of_range);
	CHECK_THROWS_AS(device.voice_state(second_voice), std::out_of_range);
	CHECK_THROWS_AS(device.close_wave_bank(AudioDevice::WaveBankHandle{}),
		std::out_of_range);

	// RAII ~SoundBank() closes its wave bank automatically.
	const AudioDevice::WaveBankHandle owned_bank =
		device.open_wave_bank("content/", "owned", { "blip" });
	{
		SoundBankDefinition definition;
		definition.source_path = "owned.json";
		definition.waves = { "blip" };
		std::unique_ptr<SoundBank> sb =
			build_sound_bank(&device, owned_bank, definition);
		CHECK(device.wave_count(owned_bank) == 1);
	}
	CHECK_THROWS_AS(device.wave_count(owned_bank), std::out_of_range);
}
