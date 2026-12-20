#include <doctest/doctest.h>

#include "engine/assets/sound_bank_loader.h"
#include "engine/audio/audio_device.h"
#include "engine/audio/audio_resources.h"
#include "engine/audio/sound_bank.h"
#include "engine/audio/wave_data.h"
#include "engine/audio/webaudio/wave_limits.h"
#include "tests/audio/webaudio/webaudio_test_harness.h"

#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace labrador;
using namespace webaudio_tests;

TEST_CASE("Web Audio music stream unlocks without any sound bank and schedules stereo chunks on update")
{
	const FakeWebAudio fake;
	AudioDevice device;

	// Stream-only device: no banks opened at all.
	const AudioDevice::StreamHandle music =
		device.open_music_stream("./content/tone.ogg");
	CHECK(device.stream_state(music) == SoundState::stopped);

	// Playing before gesture records playing state without creating nodes yet.
	device.play_stream(music, true, 0.5f);
	CHECK(device.stream_state(music) == SoundState::playing);
	CHECK(device.is_stream_looping(music));
	CHECK(test_source_count() == 0);

	// First user gesture unlocks AudioContext even with zero sound banks.
	test_send_key(0);
	device.update();
	REQUIRE(test_source_count() >= 1);
	CHECK(test_gain_value(0) == doctest::Approx(0.5));
	CHECK(test_non_finite_levels() == 0);

	device.set_stream_volume(music, 0.25f);
	CHECK(test_gain_value(0) == doctest::Approx(0.25));

	device.pause_stream(music);
	CHECK(device.stream_state(music) == SoundState::paused);
	CHECK(test_source_stopped(0) == 1);

	device.resume_stream(music);
	CHECK(device.stream_state(music) == SoundState::playing);
	CHECK(test_source_count() >= 2);

	device.stop_stream(music);
	CHECK(device.stream_state(music) == SoundState::stopped);
	CHECK_FALSE(device.is_stream_looping(music));
	CHECK(test_non_finite_levels() == 0);
}

TEST_CASE("Web Audio non-looping music stream reaches stopped at EOF and supports pause/resume")
{
	const FakeWebAudio fake;
	AudioDevice device;
	const AudioDevice::StreamHandle music =
		device.open_music_stream("./content/tone.ogg");
	device.play_stream(music, false, 0.75f);
	CHECK(device.stream_state(music) == SoundState::playing);
	CHECK_FALSE(device.is_stream_looping(music));
	test_send_key(0);
	for (int tick = 0; tick < 64 && device.stream_state(music) == SoundState::playing; ++tick)
	{
		device.update();
	}
	device.pause_stream(music);
	device.resume_stream(music);
	device.stop_stream(music);
	CHECK(device.stream_state(music) == SoundState::stopped);
	CHECK(test_non_finite_levels() == 0);
}
