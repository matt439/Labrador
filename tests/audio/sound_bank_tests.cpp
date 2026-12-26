#include <doctest/doctest.h>

#include "engine/audio/audio_device.h"
#include "engine/audio/sound_bank.h"

#include <limits>
#include <memory>
#include <stdexcept>
#include <tuple>

using namespace labrador;

// The bank a missing container produces, and what it still answers.
//
// WHAT THIS FILE CAN AND CANNOT REACH. Under SDL3, an AudioDevice without an
// output endpoint falls back to its silent software mixer rather than failing,
// so audible bank checks live under tests/audio/null/ (where the recording
// backend inspects every call) and backend-specific suites. This file
// deliberately pins the contract of SoundBank::silent(), the substitute the
// loader installs for a missing optional wave bank.
//
// tests/audio/null/null_tests.cpp covers content-backed bank calls through the
// null backend's recording. The null-only allocation case in
// audio_resources_failure_tests.cpp also records calls after restoring its
// allocation probe. These checks establish command and state behavior;
// listening remains separate.
//
// The audible bank's observable behaviour is pinned in the null configuration
// (engine/audio/null/), where tests/audio/null/null_tests.cpp reads back what
// reached the device, the clamp included. What is left here is the other bank,
// and it is a different question: not "what can a test see", but what a game
// gets when the wave bank a manifest marked optional is not on disk.
//
// SO EVERY CASE BELOW IS ABOUT SoundBank::silent() ON PURPOSE, rather than for
// want of an alternative. It is the substitute the loader installs for a
// missing container, it is reachable in every configuration, and the two
// promises it cannot keep are stated in sound_bank.h as deliberate trades. The
// one it does keep is the third: a handle nobody resolved is refused by every
// bank, because that check comes before the check for content.

TEST_CASE("a bank with no content says so, and nothing else does")
{
	const std::unique_ptr<SoundBank> bank = SoundBank::silent();

	// The whole of what audible() is for. Every other method reads it and then
	// says nothing about it, so this is the only line in the class a caller can
	// use to find out which kind of bank it was handed.
	//
	// IT IS NOT A QUESTION ABOUT THE BUILD, which is worth asserting in the
	// file most likely to be misread as saying it is. Under the null audio
	// backend a loaded bank is audible and still makes no sound: what this
	// answers is whether there was a container to open.
	CHECK(bank->audible() == false);
}

TEST_CASE("a bank with no content resolves any name, including an impossible one")
{
	const std::unique_ptr<SoundBank> bank = SoundBank::silent();

	const SoundBank::WaveHandle wave = bank->resolve_wave("no such wave");
	const SoundBank::EffectHandle effect =
		bank->resolve_effect("no such effect");

	CHECK(wave.valid());
	CHECK(effect.valid());

	// Slot zero rather than an unresolved handle, and sound_bank.cpp says why
	// in its own words: every play below rejects an unresolved handle in every
	// build, and a bank with no content must not reject a name.
	CHECK(wave.index() == 0);
	CHECK(effect.index() == 0);
}

TEST_CASE("a bank with no content cannot keep the promise resolving exists to make")
{
	const std::unique_ptr<SoundBank> bank = SoundBank::silent();

	// sound_bank.h states this trade out loud, and it is the reason silent() is
	// a named constructor a loader has to ask for rather than a state the class
	// can fall into. It is asserted here because the entire T6 guarantee of
	// this class is a throw that does not happen on the next two lines: with a
	// container present a misspelt wave name fails at load naming the wave, and
	// with it absent the same typo is nothing at all.
	CHECK_NOTHROW(std::ignore = bank->resolve_wave("bang"));
	CHECK_NOTHROW(std::ignore = bank->resolve_wave("bagn"));

	// And the two spellings are not merely both accepted, they are the same
	// answer. There is no name table to check against, so there is nothing to
	// hand back that could tell them apart.
	CHECK(bank->resolve_wave("bang").index() ==
		bank->resolve_wave("bagn").index());
}

TEST_CASE("a bank with no content plays nothing, and every verb still runs")
{
	const std::unique_ptr<SoundBank> bank = SoundBank::silent();
	const SoundBank::WaveHandle wave = bank->resolve_wave("shot");
	const SoundBank::EffectHandle effect = bank->resolve_effect("engine_loop");

	// The whole of what can be asserted about these HERE; null_tests.cpp reads
	// each one back off a device. What this case pins is narrower and is the
	// contract that survives a missing file - a game that is otherwise correct
	// runs in silence rather than throwing on a file it was never going to
	// have.
	CHECK_NOTHROW(bank->play_wave(wave));
	CHECK_NOTHROW(bank->play_effect(effect, true));
	CHECK_NOTHROW(bank->stop_effect(effect));
	CHECK_NOTHROW(bank->stop_effect(effect, true));
	CHECK_NOTHROW(bank->pause_effect(effect));
	CHECK_NOTHROW(bank->resume_effect(effect));
	CHECK_NOTHROW(bank->set_effect_volume(effect, 0.5f));
	CHECK_NOTHROW(bank->set_effect_pitch(effect, 0.5f));
	CHECK_NOTHROW(bank->set_effect_pan(effect, 0.5f));

	// Nonsense levels are accepted too - a volume five hundred times full, a
	// pitch and a pan an order of magnitude outside their range - because
	// there is nothing to play them. The clamp they would meet is above the
	// check for content, but a bank with no device behind it has nowhere to
	// show the clamped number: null_tests.cpp reads it back.
	CHECK_NOTHROW(bank->play_wave(wave, 500.0f, -12.0f, 9.0f));
	CHECK_NOTHROW(bank->play_effect(effect, false, -1.0f, 40.0f, -40.0f));
	CHECK_NOTHROW(bank->set_effect_volume(effect, 1000.0f));
	CHECK_NOTHROW(bank->set_effect_pitch(effect, -1000.0f));
	CHECK_NOTHROW(bank->set_effect_pan(effect, 1000.0f));

	// The two readers answer rather than throwing, and what they answer is
	// true: nothing is playing, because nothing can.
	CHECK(bank->effect_state(effect) == SoundState::stopped);
	CHECK(bank->is_effect_looping(effect) == false);
}

TEST_CASE("a bank with no content refuses a NaN level, as every bank does")
{
	const std::unique_ptr<SoundBank> bank = SoundBank::silent();
	const SoundBank::WaveHandle wave = bank->resolve_wave("shot");
	const SoundBank::EffectHandle effect = bank->resolve_effect("engine_loop");
	const float not_a_number = std::numeric_limits<float>::quiet_NaN();

	// The refusal is part of the clamp, so it sits above the check for
	// content with it: a NaN computed from a game's own arithmetic throws in
	// a build with no wave bank as it does in one with.
	CHECK_THROWS_AS(bank->play_wave(wave, not_a_number), std::invalid_argument);
	CHECK_THROWS_AS(bank->play_wave(wave, 1.0f, not_a_number),
		std::invalid_argument);
	CHECK_THROWS_AS(bank->play_wave(wave, 1.0f, 0.0f, not_a_number),
		std::invalid_argument);
	CHECK_THROWS_AS(bank->play_effect(effect, false, not_a_number, 0.0f, 0.0f),
		std::invalid_argument);
	CHECK_THROWS_AS(bank->set_effect_volume(effect, not_a_number),
		std::invalid_argument);
	CHECK_THROWS_AS(bank->set_effect_pitch(effect, not_a_number),
		std::invalid_argument);
	CHECK_THROWS_AS(bank->set_effect_pan(effect, not_a_number),
		std::invalid_argument);
}

TEST_CASE("a handle nobody resolved is refused by a bank with no content too")
{
	const std::unique_ptr<SoundBank> bank = SoundBank::silent();

	// Default-constructed, so unresolved.
	const SoundBank::WaveHandle never_resolved_wave;
	const SoundBank::EffectHandle never_resolved_effect;

	// A PROGRAM BUG FAILS THE SAME WAY WHATEVER CONTENT IS ON DISK, which is
	// what putting every engine-side check above the platform-side one buys.
	// With both guards BELOW the check for content, the one mistake this class
	// exists to catch loudly - a handle nobody resolved - is caught in a build
	// with audio and goes unmentioned in a build without it.
	CHECK_THROWS_AS(bank->play_wave(never_resolved_wave), std::out_of_range);
	CHECK_THROWS_AS(bank->play_effect(never_resolved_effect),
		std::out_of_range);
	CHECK_THROWS_AS(bank->stop_effect(never_resolved_effect),
		std::out_of_range);
	CHECK_THROWS_AS(bank->pause_effect(never_resolved_effect),
		std::out_of_range);
	CHECK_THROWS_AS(bank->resume_effect(never_resolved_effect),
		std::out_of_range);
	CHECK_THROWS_AS(bank->set_effect_volume(never_resolved_effect, 0.5f),
		std::out_of_range);
	CHECK_THROWS_AS(bank->set_effect_pitch(never_resolved_effect, 0.5f),
		std::out_of_range);
	CHECK_THROWS_AS(bank->set_effect_pan(never_resolved_effect, 0.5f),
		std::out_of_range);
	CHECK_THROWS_AS(std::ignore = bank->effect_state(never_resolved_effect),
		std::out_of_range);
	CHECK_THROWS_AS(
		std::ignore = bank->is_effect_looping(never_resolved_effect),
		std::out_of_range);
}

TEST_CASE("a bank no AudioResources holds has no groups to put a sound in")
{
	const std::unique_ptr<SoundBank> bank = SoundBank::silent();
	const SoundBank::WaveHandle wave = bank->resolve_wave("shot");
	const SoundBank::EffectHandle effect = bank->resolve_effect("engine_loop");

	// Groups belong to an AudioResources, so a bank built by hand and never
	// added to one cannot take a group - and says so rather than storing a
	// handle into a table it does not have. Its ungrouped plays still run.
	const SoundGroupHandle group(0);
	// out_of_range is a logic_error too, so the message is what tells this
	// throw from a refused handle.
	CHECK_THROWS_WITH_AS(bank->set_wave_group(wave, group),
		doctest::Contains("belongs to no AudioResources"), std::logic_error);
	CHECK_THROWS_WITH_AS(bank->set_effect_group(effect, group),
		doctest::Contains("belongs to no AudioResources"), std::logic_error);
	CHECK_NOTHROW(bank->play_wave(wave, 0.5f));
}

TEST_CASE("SoundBank constructor rejects null device and invalid wave bank handle")
{
	CHECK_THROWS_AS(
		SoundBank(nullptr, AudioDevice::WaveBankHandle(0),
			Registry<SoundBank::SoundEffect>("SoundEffect")),
		std::invalid_argument);
	AudioDevice device;
	CHECK_THROWS_AS(
		SoundBank(&device, AudioDevice::WaveBankHandle(),
			Registry<SoundBank::SoundEffect>("SoundEffect")),
		std::out_of_range);
}
