#include <doctest/doctest.h>

#include "engine/audio/audio_device.h"
#include "tests/audio/webaudio/webaudio_test_harness.h"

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
	// Schedule initial chunks (tone.ogg is ~0.35 s, > 4096 frames at 48 kHz),
	// pause and resume mid-stream, then advance the fake clock to natural EOF.
	device.update();
	REQUIRE(test_source_count() >= 2);
	device.pause_stream(music);
	CHECK(device.stream_state(music) == SoundState::paused);
	device.resume_stream(music);
	CHECK(device.stream_state(music) == SoundState::playing);
	for (int tick = 0; tick < 64 && device.stream_state(music) == SoundState::playing; ++tick)
	{
		test_advance_clock(0.1);
		test_finish_ended_sources();
		device.update();
	}
	CHECK(device.stream_state(music) == SoundState::stopped);
	device.stop_stream(music);
	CHECK(device.stream_state(music) == SoundState::stopped);
	CHECK(test_non_finite_levels() == 0);
}

TEST_CASE("Web Audio stream ignores chunks with NaN duration without stalling later chunks")
{
	const FakeWebAudio fake;
	AudioDevice device;
	const AudioDevice::StreamHandle music =
		device.open_music_stream("./content/tone.ogg");
	device.play_stream(music, true, 0.5f);
	test_send_key(0);

	// First pump sees a NaN AudioBuffer.duration; the chunk must be skipped
	// without poisoning stream.next_time so a later valid chunk still schedules.
	test_set_nan_buffer_duration(1);
	device.update();
	test_set_nan_buffer_duration(0);
	CHECK(test_source_count() == 0);
	device.update();
	CHECK(test_source_count() >= 1);
	CHECK(test_non_finite_levels() == 0);
}

TEST_CASE("Web Audio active stream survives suspend/resume and closes cleanly")
{
	const FakeWebAudio fake;
	AudioDevice device;
	const AudioDevice::StreamHandle music =
		device.open_music_stream("./content/tone.ogg");
	device.play_stream(music, true, 0.5f);
	test_send_key(0);
	device.update();
	CHECK(device.stream_state(music) == SoundState::playing);
	device.suspend();
	device.update();
	device.resume();
	device.update();
	CHECK(device.stream_state(music) == SoundState::playing);
	device.close_music_stream(music);
	CHECK_THROWS_AS(device.stream_state(music), std::out_of_range);
	CHECK_NOTHROW(device.close_music_stream(music));
}

TEST_CASE("Web Audio stream-only unlocked() and MusicStream RAII close active stream")
{
	const FakeWebAudio fake;
	AudioDevice device;
	CHECK_FALSE(device.unlocked());
	const AudioDevice::StreamHandle handle =
		device.open_music_stream("./content/tone.ogg");
	{
		MusicStream stream(&device, handle);
		stream.play(true, 0.5f);
		test_send_key(0);
		CHECK(device.unlocked());
		device.update();
		CHECK(test_source_count() >= 1);
	}
	CHECK_THROWS_AS(std::ignore = device.stream_state(handle), std::out_of_range);
}
