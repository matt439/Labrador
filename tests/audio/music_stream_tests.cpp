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

	MusicStream unowned(&device, handle);
	AudioResources resources;
	const AudioResources::SoundGroupHandle group = resources.add_sound_group("music");
	CHECK_THROWS_AS(unowned.set_group(group), std::logic_error);

	const AudioDevice::StreamHandle handle2 =
		device.open_music_stream("./content/tone.ogg");
	resources.add_music("owned", std::make_unique<MusicStream>(&device, handle2));
	MusicStream* const grouped_stream = resources.music("owned");
	REQUIRE(grouped_stream != nullptr);

	AudioResources other;
	other.add_sound_group("g0");
	const AudioResources::SoundGroupHandle foreign_group = other.add_sound_group("g1");
	CHECK_THROWS_AS(grouped_stream->set_group(foreign_group), std::out_of_range);

	CHECK_NOTHROW(grouped_stream->play(false, -0.5f));
	CHECK(grouped_stream->state() == SoundState::playing);
	CHECK_NOTHROW(grouped_stream->set_volume(std::numeric_limits<float>::infinity()));
	grouped_stream->set_group(group);
	resources.set_group_volume(group, 0.5f);
	grouped_stream->pause();
	grouped_stream->set_group(AudioResources::SoundGroupHandle{});
	grouped_stream->stop();
#ifdef LABRADOR_TEST_NULL_AUDIO
	const std::vector<RecordedSound>& calls = recorded_sounds(device);
	std::vector<RecordedSound> stream_calls;
	for (const RecordedSound& call : calls)
	{
		if (call.stream == handle2)
		{
			stream_calls.push_back(call);
		}
	}
	int play_idx = -1;
	int inf_idx = -1;
	int half_idx = -1;
	int pause_idx = -1;
	int ungroup_idx = -1;
	int stop_idx = -1;
	for (int index = 0; index < static_cast<int>(stream_calls.size()); ++index)
	{
		const RecordedSound& call = stream_calls[static_cast<std::size_t>(index)];
		if (play_idx < 0 && call.call == SoundCall::play_stream &&
			call.volume == doctest::Approx(0.0f))
		{
			play_idx = index;
		}
		else if (play_idx >= 0 && inf_idx < 0 &&
			call.call == SoundCall::set_stream_volume &&
			call.volume == doctest::Approx(1.0f))
		{
			inf_idx = index;
		}
		else if (inf_idx >= 0 && half_idx < 0 &&
			call.call == SoundCall::set_stream_volume &&
			call.volume == doctest::Approx(0.5f))
		{
			half_idx = index;
		}
		else if (half_idx >= 0 && pause_idx < 0 &&
			call.call == SoundCall::pause_stream)
		{
			pause_idx = index;
		}
		else if (pause_idx >= 0 && ungroup_idx < 0 &&
			call.call == SoundCall::set_stream_volume &&
			call.volume == doctest::Approx(1.0f))
		{
			ungroup_idx = index;
		}
		else if (ungroup_idx >= 0 && stop_idx < 0 &&
			call.call == SoundCall::stop_stream)
		{
			stop_idx = index;
		}
	}
	CHECK(play_idx >= 0);
	CHECK(inf_idx > play_idx);
	CHECK(half_idx > inf_idx);
	CHECK(pause_idx > half_idx);
	CHECK(ungroup_idx > pause_idx);
	CHECK(stop_idx > ungroup_idx);
#endif
	CHECK_THROWS_AS(device.close_music_stream(AudioDevice::StreamHandle()),
		std::out_of_range);

	const AudioDevice::StreamHandle owned_handle =
		device.open_music_stream("./content/tone.ogg");
	{
		MusicStream owned(&device, owned_handle);
		CHECK(owned.audible());
	}
	CHECK_THROWS_AS(std::ignore = device.stream_state(owned_handle), std::out_of_range);
	CHECK_NOTHROW(device.close_music_stream(owned_handle));

	// Closed stream handle refusals and AudioResources music slot errors/replacement.
	CHECK_THROWS_AS(device.play_stream(owned_handle, false, 0.5f), std::out_of_range);
	CHECK_THROWS_AS(device.pause_stream(owned_handle), std::out_of_range);
	CHECK_THROWS_AS(device.resume_stream(owned_handle), std::out_of_range);
	CHECK_THROWS_AS(device.stop_stream(owned_handle), std::out_of_range);
	CHECK_THROWS_AS(device.set_stream_volume(owned_handle, 0.5f), std::out_of_range);
	CHECK_THROWS_AS(std::ignore = device.is_stream_looping(owned_handle), std::out_of_range);

	AudioResources res;
	CHECK_THROWS_AS(res.resolve_music("missing"), std::out_of_range);
	CHECK_THROWS_AS(res.music(AudioResources::MusicHandle()), std::out_of_range);
	const AudioDevice::StreamHandle s1 = device.open_music_stream("./content/tone.ogg");
	const AudioDevice::StreamHandle s2 = device.open_music_stream("./content/tone.ogg");
	res.add_music("bgm", std::make_unique<MusicStream>(&device, s1));
	res.add_music("bgm", std::make_unique<MusicStream>(&device, s2));
	CHECK_THROWS_AS(std::ignore = device.stream_state(s1), std::out_of_range);
	CHECK(res.music("bgm")->audible());
	const AudioResources::MusicHandle bgm = res.resolve_music("bgm");
	res.release_music(bgm);
	CHECK_THROWS_AS(std::ignore = res.music("bgm"), std::out_of_range);
	const SoundGroupHandle music_group = res.add_sound_group("music");
	CHECK_NOTHROW(res.set_group_volume(music_group, 0.25f));
}
