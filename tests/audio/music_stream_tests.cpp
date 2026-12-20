#include <doctest/doctest.h>

#include "engine/audio/audio_device.h"
#include "engine/audio/audio_resources.h"
#include "engine/audio/music_stream.h"

#ifdef LABRADOR_TEST_NULL_AUDIO
#include "engine/audio/null/recording.h"
#endif

#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>

using namespace labrador;

TEST_CASE("MusicStream::silent validates levels and groups without playing")
{
	AudioResources resources;
	const AudioResources::SoundGroupHandle music_group =
		resources.add_sound_group("music");
	resources.add_music("silent_track", MusicStream::silent());

	MusicStream* track = resources.music("silent_track");
	REQUIRE(track != nullptr);
	CHECK_FALSE(track->audible());
	CHECK(track->state() == SoundState::stopped);
	CHECK_FALSE(track->is_looping());

	const float nan = std::numeric_limits<float>::quiet_NaN();
	CHECK_THROWS_AS(track->play(true, nan), std::invalid_argument);
	CHECK_THROWS_AS(track->set_volume(nan), std::invalid_argument);

	CHECK_NOTHROW(track->set_group(music_group));
	CHECK_NOTHROW(track->play(true, 0.5f));
	CHECK(track->state() == SoundState::stopped);
	CHECK_NOTHROW(track->pause());
	CHECK_NOTHROW(track->resume());
	CHECK_NOTHROW(track->stop());
}

TEST_CASE("MusicStream and AudioResources manage lifecycle, clamping, and group volume propagation")
{
	AudioDevice device;
	const AudioDevice::StreamHandle handle =
		device.open_music_stream("./content/tone.ogg");

	AudioResources resources;
	const AudioResources::SoundGroupHandle music_group =
		resources.add_sound_group("music");
	resources.add_music("theme",
		std::make_unique<MusicStream>(&device, handle));

	const AudioResources::MusicHandle resolved =
		resources.resolve_music("theme");
	MusicStream* track = resources.music(resolved);
	REQUIRE(track != nullptr);
	CHECK(track->audible());
	CHECK(track->state() == SoundState::stopped);

	track->set_group(music_group);
	resources.set_group_volume(music_group, 0.5f);

	const float nan = std::numeric_limits<float>::quiet_NaN();
	CHECK_THROWS_AS(track->play(true, nan), std::invalid_argument);
	CHECK_THROWS_AS(track->set_volume(nan), std::invalid_argument);

	// Clamping > 1.0f to 1.0f * group(0.5) == 0.5.
	track->play(true, 2.0f);
	CHECK(track->state() == SoundState::playing);
	CHECK(track->is_looping());

	// Changing group volume updates the active stream immediately.
	resources.set_group_volume(music_group, 0.25f);

	track->pause();
	CHECK(track->state() == SoundState::paused);

	track->resume();
	CHECK(track->state() == SoundState::playing);

	track->set_volume(0.8f);
	track->stop();
	CHECK(track->state() == SoundState::stopped);
	CHECK_FALSE(track->is_looping());

#ifdef LABRADOR_TEST_NULL_AUDIO
	const std::vector<RecordedSound>& calls = recorded_sounds(device);
	REQUIRE(calls.size() == 6);
	CHECK(calls[0].call == SoundCall::play_stream);
	CHECK(calls[0].stream == handle);
	CHECK(calls[0].loop);
	CHECK(calls[0].volume == doctest::Approx(0.5f));
	CHECK(calls[1].call == SoundCall::set_stream_volume);
	CHECK(calls[1].volume == doctest::Approx(0.25f));
	CHECK(calls[2].call == SoundCall::pause_stream);
	CHECK(calls[3].call == SoundCall::resume_stream);
	CHECK(calls[4].call == SoundCall::set_stream_volume);
	CHECK(calls[4].volume == doctest::Approx(0.2f));
	CHECK(calls[5].call == SoundCall::stop_stream);
#endif

	resources.release_music(resolved);
	CHECK_THROWS_AS(resources.music(resolved), std::out_of_range);

	// Releasing MusicStream closes its underlying AudioDevice handle.
	CHECK_THROWS_AS(std::ignore = device.stream_state(handle), std::out_of_range);
	CHECK_NOTHROW(device.close_music_stream(handle));
}

TEST_CASE("MusicStream constructor validates arguments and close_music_stream enforces lifetime")
{
	AudioDevice device;
	const AudioDevice::StreamHandle handle =
		device.open_music_stream("./content/tone.ogg");

	CHECK_THROWS_AS(MusicStream(nullptr, handle), std::invalid_argument);
	CHECK_THROWS_AS(MusicStream(&device, AudioDevice::StreamHandle()),
		std::out_of_range);
	CHECK_THROWS_AS(device.close_music_stream(AudioDevice::StreamHandle()),
		std::out_of_range);

	{
		MusicStream owned(&device, handle);
		CHECK(owned.audible());
	}
	CHECK_THROWS_AS(std::ignore = device.stream_state(handle), std::out_of_range);
	CHECK_NOTHROW(device.close_music_stream(handle));
}
