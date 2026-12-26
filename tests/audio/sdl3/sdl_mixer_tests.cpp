#include <doctest/doctest.h>

#include "engine/audio/audio_device.h"
#include "engine/audio/sdl3/device_recovery.h"
#include "engine/audio/sdl3/mixer.h"
#include "engine/audio/sdl3/stream_decoder.h"
#include "engine/audio/wave_data.h"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using namespace labrador;

namespace
{
	struct RecoveryEngine
	{
		bool output = true;
		bool reset_output = false;
		bool reset_throws = false;
		int updates = 0;
		int resets = 0;

		bool update()
		{
			++this->updates;
			return this->output;
		}

		bool reset()
		{
			++this->resets;
			if (this->reset_throws)
			{
				throw std::runtime_error("reset failure");
			}
			this->output = this->reset_output;
			return this->output;
		}
	};

	using Clock = detail::DeviceRecovery::Clock;
	const Clock::time_point start = Clock::time_point{};

	detail::MixerWave make_mono_wave(std::vector<int16_t> samples,
		int sample_rate = detail::mixer_sample_rate,
		int loop_start = 0, int loop_length = 0)
	{
		detail::MixerWave wave;
		wave.channels = 1;
		wave.sample_rate = sample_rate;
		wave.frame_count = static_cast<int>(samples.size());
		if (loop_length > 0)
		{
			wave.loop_start = loop_start;
			wave.loop_end = loop_start + loop_length;
		}
		else
		{
			wave.loop_start = 0;
			wave.loop_end = wave.frame_count;
		}
		wave.samples = std::move(samples);
		return wave;
	}

	detail::MixerWave make_stereo_wave(std::vector<int16_t> samples,
		int sample_rate = detail::mixer_sample_rate)
	{
		detail::MixerWave wave;
		wave.channels = 2;
		wave.sample_rate = sample_rate;
		wave.frame_count = static_cast<int>(samples.size() / 2u);
		wave.loop_start = 0;
		wave.loop_end = wave.frame_count;
		wave.samples = std::move(samples);
		return wave;
	}
}

TEST_CASE("SDL3 audio recovery leaves healthy output alone")
{
	detail::DeviceRecovery recovery;
	RecoveryEngine engine;
	recovery.update(engine, start);
	recovery.update(engine, start + std::chrono::seconds(2));
	CHECK(engine.updates == 2);
	CHECK(engine.resets == 0);
}

TEST_CASE("SDL3 audio retries initially silent output at one second intervals")
{
	detail::DeviceRecovery recovery;
	RecoveryEngine engine;
	engine.output = false;
	recovery.update(engine, start);
	CHECK(engine.resets == 1);
	engine.reset_output = true;
	recovery.update(engine, start + std::chrono::milliseconds(999));
	CHECK(engine.resets == 1);
	CHECK_FALSE(engine.output);
	recovery.update(engine, start + std::chrono::seconds(1));
	CHECK(engine.resets == 2);
	CHECK(engine.output);
	recovery.update(engine, start + std::chrono::seconds(2));
	CHECK(engine.resets == 2);
}

TEST_CASE("SDL3 audio keeps retrying a reset that finds no output, and a fresh loss starts a new interval")
{
	detail::DeviceRecovery recovery;
	RecoveryEngine engine;
	engine.output = false;
	recovery.update(engine, start);
	CHECK(engine.resets == 1);
	recovery.update(engine, start + std::chrono::seconds(1));
	CHECK(engine.resets == 2);
	engine.reset_output = true;
	recovery.update(engine, start + std::chrono::seconds(2));
	REQUIRE(engine.output);
	engine.output = false;
	recovery.update(engine, start + std::chrono::milliseconds(2001));
	CHECK(engine.resets == 4);
}

TEST_CASE("SDL3 audio defers silent recovery while suspended and retries on resume")
{
	detail::DeviceRecovery recovery;
	RecoveryEngine engine;
	engine.output = false;
	recovery.update(engine, start);
	std::chrono::milliseconds suspended_time(200);
	SUBCASE("resume before the failed-reset deadline") {}
	SUBCASE("remain suspended past the failed-reset deadline")
	{
		suspended_time = std::chrono::milliseconds(2000);
	}
	recovery.suspend();
	recovery.update(engine, start + suspended_time);
	CHECK(engine.updates == 1);
	CHECK(engine.resets == 1);
	recovery.resume();
	engine.reset_output = true;
	recovery.update(engine, start + suspended_time + std::chrono::milliseconds(1));
	CHECK(engine.resets == 2);
	CHECK(engine.output);
}

TEST_CASE("SDL3 audio resume retries output that became silent while suspended")
{
	detail::DeviceRecovery recovery;
	RecoveryEngine engine;
	recovery.update(engine, start);
	recovery.suspend();
	engine.output = false;
	engine.reset_output = true;
	recovery.resume();
	recovery.update(engine, start + std::chrono::milliseconds(1));
	CHECK(engine.resets == 1);
	CHECK(engine.output);
}

TEST_CASE("SDL3 audio reset exceptions propagate and retain the retry interval")
{
	detail::DeviceRecovery recovery;
	RecoveryEngine engine;
	engine.output = false;
	engine.reset_throws = true;
	CHECK_THROWS_WITH_AS(recovery.update(engine, start), "reset failure", std::runtime_error);
	engine.reset_throws = false;
	engine.reset_output = true;
	recovery.update(engine, start + std::chrono::milliseconds(999));
	CHECK(engine.resets == 1);
	recovery.update(engine, start + std::chrono::seconds(1));
	CHECK(engine.resets == 2);
	CHECK(engine.output);
}

TEST_CASE("SoftwareMixer mixes mono and stereo waves with volume, pan, and clamping")
{
	detail::SoftwareMixer mixer;
	detail::MixerBank bank;
	bank.waves.push_back(make_mono_wave({ 16384, 16384 }));
	bank.waves.push_back(make_stereo_wave({ 16384, -16384, 32767, -32768 }));
	const int bank_id = mixer.add_bank(std::move(bank));

	const int mono_voice = mixer.add_voice(bank_id, 0);
	mixer.play_voice(mono_voice, false, 0.5f, 0.0f, -1.0f);
	float out[4] = {};
	mixer.mix(out, 2);
	CHECK(out[0] == doctest::Approx(0.25f));
	CHECK(out[1] == doctest::Approx(0.0f));
	CHECK(out[2] == doctest::Approx(0.25f));
	CHECK(out[3] == doctest::Approx(0.0f));
	CHECK(mixer.voice_state(mono_voice) == SoundState::stopped);

	const int stereo_voice = mixer.add_voice(bank_id, 1);
	mixer.play_voice(stereo_voice, false, 1.0f, 0.0f, 0.0f);
	mixer.play_one_shot(bank_id, 0, 1.0f, 0.0f, 0.0f);
	mixer.play_one_shot(bank_id, 0, 1.0f, 0.0f, 0.0f);
	mixer.mix(out, 2);
	CHECK(out[0] == doctest::Approx(1.0f));
	CHECK(out[1] == doctest::Approx(0.5f));
	CHECK(out[2] == doctest::Approx(1.0f));
	CHECK(out[3] == doctest::Approx(0.0f));
}

TEST_CASE("SoftwareMixer resamples by sample rate and 2^pitch")
{
	detail::SoftwareMixer mixer;
	detail::MixerBank bank;
	bank.waves.push_back(make_mono_wave({ 0, 16384, 32767, 0 }, 24000));
	const int bank_id = mixer.add_bank(std::move(bank));
	const int voice = mixer.add_voice(bank_id, 0);

	// 24 kHz at pitch 0 advances 0.5 source frames per 48 kHz output frame.
	mixer.play_voice(voice, false, 1.0f, 0.0f, 0.0f);
	float out[8] = {};
	mixer.mix(out, 4);
	CHECK(out[0] == doctest::Approx(0.0f));
	CHECK(out[2] == doctest::Approx(0.25f));
	CHECK(out[4] == doctest::Approx(0.5f));
	CHECK(mixer.voice_state(voice) == SoundState::playing);

	// Pitch +1 doubles step to 1.0 source frame per output frame.
	mixer.stop_voice(voice, true);
	mixer.play_voice(voice, false, 1.0f, 1.0f, 0.0f);
	mixer.mix(out, 4);
	CHECK(out[0] == doctest::Approx(0.0f));
	CHECK(out[2] == doctest::Approx(0.5f));
	CHECK(mixer.voice_state(voice) == SoundState::stopped);
}

TEST_CASE("SoftwareMixer loops intro+region and lets non-immediate stop play its tail")
{
	detail::SoftwareMixer mixer;
	detail::MixerBank bank;
	// Intro: [4096], Loop [1..3): [8192, 16384], Tail: [24576]
	bank.waves.push_back(make_mono_wave({ 4096, 8192, 16384, 24576 },
		detail::mixer_sample_rate, 1, 2));
	const int bank_id = mixer.add_bank(std::move(bank));
	const int voice = mixer.add_voice(bank_id, 0);

	mixer.play_voice(voice, true, 1.0f, 0.0f, 0.0f);
	CHECK(mixer.is_voice_looping(voice));

	float out[10] = {};
	mixer.mix(out, 5);
	CHECK(out[0] == doctest::Approx(4096.0f / 32768.0f));
	CHECK(out[2] == doctest::Approx(8192.0f / 32768.0f));
	CHECK(out[4] == doctest::Approx(16384.0f / 32768.0f));
	CHECK(out[6] == doctest::Approx(8192.0f / 32768.0f));
	CHECK(out[8] == doctest::Approx(16384.0f / 32768.0f));
	CHECK(mixer.voice_state(voice) == SoundState::playing);

	// Non-immediate stop clears looping and plays out through the tail (frame 3).
	mixer.stop_voice(voice, false);
	CHECK_FALSE(mixer.is_voice_looping(voice));
	CHECK(mixer.voice_state(voice) == SoundState::playing);

	float tail[4] = {};
	mixer.mix(tail, 2);
	CHECK(tail[0] == doctest::Approx(24576.0f / 32768.0f));
	CHECK(tail[2] == doctest::Approx(0.0f));
	CHECK(mixer.voice_state(voice) == SoundState::stopped);
}

TEST_CASE("SoftwareMixer pause, suspend, reset_playback, and one-shot pool stealing")
{
	detail::SoftwareMixer mixer;
	detail::MixerBank bank;
	bank.waves.push_back(make_mono_wave({ 4096, 8192, 16384, 24576 }));
	const int bank_id = mixer.add_bank(std::move(bank));
	const int voice = mixer.add_voice(bank_id, 0);

	mixer.play_voice(voice, true, 1.0f, 0.0f, 0.0f);
	float one_frame[2] = {};
	mixer.mix(one_frame, 1);
	CHECK(one_frame[0] == doctest::Approx(4096.0f / 32768.0f));

	mixer.pause_voice(voice);
	CHECK(mixer.voice_state(voice) == SoundState::paused);
	mixer.mix(one_frame, 1);
	CHECK(one_frame[0] == doctest::Approx(0.0f));

	// play_voice on a paused voice resumes without resetting cursor or loop.
	mixer.play_voice(voice, false, 1.0f, 0.0f, 0.0f);
	CHECK(mixer.voice_state(voice) == SoundState::playing);
	CHECK(mixer.is_voice_looping(voice));
	mixer.mix(one_frame, 1);
	CHECK(one_frame[0] == doctest::Approx(8192.0f / 32768.0f));

	// Suspend silences output, preserves persistent cursor, and drops one-shots.
	mixer.play_one_shot(bank_id, 0, 1.0f, 0.0f, 0.0f);
	mixer.suspend();
	CHECK(mixer.suspended());
	mixer.play_one_shot(bank_id, 0, 1.0f, 0.0f, 0.0f);
	mixer.mix(one_frame, 1);
	CHECK(one_frame[0] == doctest::Approx(0.0f));

	mixer.resume();
	CHECK_FALSE(mixer.suspended());
	mixer.mix(one_frame, 1);
	CHECK(one_frame[0] == doctest::Approx(16384.0f / 32768.0f));

	// reset_playback stops persistent voices and drops one-shots; handles remain valid.
	mixer.play_one_shot(bank_id, 0, 1.0f, 0.0f, 0.0f);
	mixer.reset_playback();
	CHECK(mixer.voice_state(voice) == SoundState::stopped);
	CHECK_FALSE(mixer.is_voice_looping(voice));
	mixer.mix(one_frame, 1);
	CHECK(one_frame[0] == doctest::Approx(0.0f));

	// Pool stealing: firing more than max_one_shots stays bounded and mixes cleanly.
	for (std::size_t i = 0; i < detail::max_one_shots + 10u; ++i)
	{
		mixer.play_one_shot(bank_id, 0, 0.01f, 0.0f, 0.0f);
	}
	mixer.mix(one_frame, 1);
	CHECK(one_frame[0] > 0.0f);
}

TEST_CASE("SDL3 AudioDevice opens XWB and memory banks and reports missing containers and waves")
{
	AudioDevice device;

	const AudioDevice::WaveBankHandle tones = device.open_wave_bank(
		"./content/", "tones", { "ping", "chime", "drone" });
	CHECK(device.wave_index(tones, "ping") >= 0);
	CHECK(device.wave_index(tones, "missing") == -1);

	const AudioDevice::WaveBankHandle adpcm = device.open_wave_bank(
		"./content/", "ping_adpcm", { "ping" });
	CHECK(device.wave_index(adpcm, "ping") == 0);

	const AudioDevice::WaveBankHandle looped = device.open_wave_bank(
		"./content/", "loop_region", { "looped", "whole" });
	const AudioDevice::VoiceHandle voice = device.create_voice(looped, 0);
	device.play_voice(voice, true, 0.0f, 0.0f, 0.0f);
	CHECK(device.voice_state(voice) == SoundState::playing);
	CHECK(device.is_voice_looping(voice));
	device.pause_voice(voice);
	CHECK(device.voice_state(voice) == SoundState::paused);
	device.resume_voice(voice);
	CHECK(device.voice_state(voice) == SoundState::playing);
	device.stop_voice(voice, true);
	CHECK(device.voice_state(voice) == SoundState::stopped);

	CHECK_THROWS_WITH_AS(
		std::ignore = device.open_wave_bank("./content/", "no_such_bank", { "ping" }),
		doctest::Contains("no_such_bank.xwb"), std::runtime_error);
	CHECK_THROWS_WITH_AS(
		std::ignore = device.open_wave_bank("./content/", "tones", { "not_in_bank" }),
		doctest::Contains("not_in_bank"), std::out_of_range);

	AudioDevice::WaveBankHandle memory_bank;
	{
		WaveData wave;
		wave.name = "beep";
		wave.channels = 1;
		wave.sample_rate = 48000;
		wave.samples.assign(256u, static_cast<int16_t>(1000));
		wave.loop_start = 16;
		wave.loop_length = 64;
		WaveBankData data;
		data.name = "mem";
		data.waves.push_back(std::move(wave));
		memory_bank = device.open_memory_bank(std::move(data));
	}
	CHECK(device.wave_index(memory_bank, "beep") == 0);
	const AudioDevice::VoiceHandle mem_voice = device.create_voice(memory_bank, 0);
	device.play_voice(mem_voice, true, 0.0f, 0.0f, 0.0f);
	CHECK(device.voice_state(mem_voice) == SoundState::playing);
	device.stop_voice(mem_voice, true);
	CHECK(device.voice_state(mem_voice) == SoundState::stopped);
}

TEST_CASE("SoftwareMixer mixes ring-buffered music streams, respects pause/stop, and drains EOF")
{
	detail::SoftwareMixer mixer;
	const int stream = mixer.add_stream(8);
	CHECK(mixer.stream_state(stream) == SoundState::stopped);

	mixer.play_stream(stream, false, 0.5f);
	const std::uint64_t gen = mixer.stream_generation(stream);
	CHECK(mixer.stream_state(stream) == SoundState::playing);
	CHECK(mixer.stream_writable_frames(stream) == 8);

	const float samples[8] = {
		0.4f, 0.8f,
		0.6f, 0.2f,
		0.2f, 0.4f,
		0.8f, 0.6f
	};
	// Stale generation is silently discarded.
	mixer.push_stream_frames(stream, samples, 4, false, gen + 99u);
	CHECK(mixer.stream_writable_frames(stream) == 8);

	// Matching generation writes 4 stereo frames and marks EOF.
	mixer.push_stream_frames(stream, samples, 4, true, gen);
	CHECK(mixer.stream_writable_frames(stream) == 4);

	float out[4] = {};
	mixer.mix(out, 2);
	CHECK(out[0] == doctest::Approx(0.2f));
	CHECK(out[1] == doctest::Approx(0.4f));
	CHECK(out[2] == doctest::Approx(0.3f));
	CHECK(out[3] == doctest::Approx(0.1f));
	CHECK(mixer.stream_state(stream) == SoundState::playing);

	mixer.pause_stream(stream);
	mixer.mix(out, 2);
	CHECK(out[0] == doctest::Approx(0.0f));
	CHECK(mixer.stream_state(stream) == SoundState::paused);

	mixer.resume_stream(stream);
	mixer.set_stream_volume(stream, 1.0f);
	mixer.mix(out, 2);
	CHECK(out[0] == doctest::Approx(0.2f));
	CHECK(out[1] == doctest::Approx(0.4f));
	CHECK(out[2] == doctest::Approx(0.8f));
	CHECK(out[3] == doctest::Approx(0.6f));
	// Ring drained after EOF -> auto-stopped.
	CHECK(mixer.stream_state(stream) == SoundState::stopped);

	// Advance read/write cursor mid-ring and push frames spanning the wrap boundary.
	mixer.play_stream(stream, false, 1.0f);
	const std::uint64_t wrap_gen = mixer.stream_generation(stream);
	const float seed[12] = {
		0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f,
		0.7f, 0.8f, 0.9f, 1.0f, 0.2f, 0.3f
	};
	mixer.push_stream_frames(stream, seed, 6, false, wrap_gen);
	float drain[12] = {};
	mixer.mix(drain, 6);
	const float wrap_samples[8] = {
		0.25f, -0.25f,
		0.5f, -0.5f,
		0.75f, -0.75f,
		1.0f, -1.0f
	};
	mixer.push_stream_frames(stream, wrap_samples, 4, false, wrap_gen);
	float wrapped_out[8] = {};
	mixer.mix(wrapped_out, 4);
	for (int index = 0; index < 8; ++index)
	{
		CHECK(wrapped_out[index] == doctest::Approx(wrap_samples[index]));
	}

	// stop_stream increments generation, rejects stale pushes, and outputs silence.
	mixer.push_stream_frames(stream, wrap_samples, 2, false, wrap_gen);
	mixer.stop_stream(stream);
	CHECK(mixer.stream_state(stream) == SoundState::stopped);
	CHECK(mixer.stream_generation(stream) > wrap_gen);
	mixer.push_stream_frames(stream, wrap_samples, 2, false, wrap_gen);
	CHECK(mixer.stream_writable_frames(stream) == 8);
	float silence[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	mixer.mix(silence, 2);
	CHECK(silence[0] == doctest::Approx(0.0f));
	CHECK(silence[1] == doctest::Approx(0.0f));
	mixer.reset_playback();
	CHECK(mixer.stream_state(stream) == SoundState::stopped);
}

TEST_CASE("SDL3 AudioDevice opens and pumps streamed Ogg Vorbis music")
{
	AudioDevice device;
	const AudioDevice::StreamHandle music =
		device.open_music_stream("./content/tone.ogg");
	CHECK(device.stream_state(music) == SoundState::stopped);

	device.play_stream(music, true, 0.0f);
	CHECK(device.stream_state(music) == SoundState::playing);
	CHECK(device.is_stream_looping(music));
	device.update();
	CHECK(device.stream_state(music) == SoundState::playing);

	device.pause_stream(music);
	CHECK(device.stream_state(music) == SoundState::paused);
	device.resume_stream(music);
	CHECK(device.stream_state(music) == SoundState::playing);
	device.stop_stream(music);
	CHECK(device.stream_state(music) == SoundState::stopped);
	CHECK_FALSE(device.is_stream_looping(music));
	device.close_music_stream(music);
	CHECK_THROWS_AS(std::ignore = device.stream_state(music), std::out_of_range);
}

TEST_CASE("SDL3 SoftwareMixer sanitizes NaN streams, wraps extreme pitch, and stops empty looping streams")
{
	detail::SoftwareMixer mixer;
	detail::MixerBank bank;
	bank.waves.push_back(make_mono_wave({ 1000, -1000, 1000, -1000 }));
	const int bank_idx = mixer.add_bank(std::move(bank));
	const int voice_idx = mixer.add_voice(bank_idx, 0);

	// Extreme finite and infinite pitch must never hang mix_source.
	mixer.play_voice(voice_idx, true, 0.5f, 100.0f, 0.0f);
	float out[16] = {};
	mixer.mix(out, 8);
	for (const float sample : out)
	{
		CHECK(std::isfinite(sample));
	}
	mixer.set_voice_pitch(voice_idx, std::numeric_limits<float>::infinity());
	mixer.mix(out, 8);
	for (const float sample : out)
	{
		CHECK(std::isfinite(sample));
	}
	mixer.stop_voice(voice_idx, true);

	// NaN samples from a corrupt stream are clamped to 0 rather than leaking NaN.
	const int stream = mixer.add_stream(8);
	mixer.play_stream(stream, false, 1.0f);
	const std::uint64_t gen = mixer.stream_generation(stream);
	const float nan_frame[2] = {
		std::numeric_limits<float>::quiet_NaN(),
		std::numeric_limits<float>::infinity()
	};
	mixer.push_stream_frames(stream, nan_frame, 1, false, gen);
	float stream_out[2] = {};
	mixer.mix(stream_out, 1);
	CHECK(stream_out[0] == 0.0f);
	CHECK(stream_out[1] == 0.0f);

	// Looping stream reaching EOF with no buffered frames stops cleanly.
	const int loop_stream = mixer.add_stream(8);
	mixer.play_stream(loop_stream, true, 1.0f);
	const std::uint64_t loop_gen = mixer.stream_generation(loop_stream);
	mixer.push_stream_frames(loop_stream, nullptr, 0, true, loop_gen);
	CHECK(mixer.stream_state(loop_stream) == SoundState::stopped);

	mixer.close_stream(stream);
	CHECK(mixer.stream_state(stream) == SoundState::stopped);
	CHECK(mixer.stream_writable_frames(stream) == 0);
}

TEST_CASE("SDL3 StreamDecoder owns scratch sizing and resamples 24, 44.1, and 96 kHz streams")
{
	// Bare StreamDecoder with default-empty decoded_scratch still decodes safely.
	detail::StreamDecoder bare;
	bare.decoder = detail::OggVorbisStream::open_file("./content/tone.ogg");
	bare.source_rate = bare.decoder.sample_rate();
	const int bare_frames = bare.decode_frames(1024, false);
	CHECK(bare_frames == 1024);
	CHECK(bare.decoded_scratch.size() >=
		static_cast<std::size_t>(detail::StreamDecoder::chunk_frames) * 2u);

	struct RateCase
	{
		const char* path;
		int rate;
	};
	const RateCase cases[] = {
		{ "./content/tone_24k.ogg", 24000 },
		{ "./content/tone_44k.ogg", 44100 },
		{ "./content/tone_96k.ogg", 96000 },
	};
	for (const RateCase& entry : cases)
	{
		CAPTURE(entry.path);
		detail::OggVorbisStream stream =
			detail::OggVorbisStream::open_file(entry.path);
		REQUIRE(stream.sample_rate() == entry.rate);

		detail::StreamDecoder decoder;
		decoder.initialize(std::move(stream), 24000);
		int total = 0;
		double energy = 0.0;
		while (!decoder.eof_reached && total < 60000)
		{
			const int got = decoder.decode_frames(2048, false);
			REQUIRE(got == static_cast<int>(decoder.output_scratch.size() / 2u));
			for (const float sample : decoder.output_scratch)
			{
				CHECK(std::isfinite(sample));
				energy += static_cast<double>(sample) * static_cast<double>(sample);
			}
			total += got;
		}
		CHECK(decoder.eof_reached);
		// 0.35 s at 48 kHz output rate is ~16800 frames regardless of source rate.
		CHECK(total >= 15000);
		CHECK(total <= 18500);
		CHECK(std::sqrt(energy / static_cast<double>(total * 2)) > 0.03);

		// Looping decode stays non-empty across chunk boundaries and source wrap.
		decoder.reset_stream_state();
		REQUIRE(decoder.decoder.rewind());
		int looped = 0;
		for (int i = 0; i < 12; ++i)
		{
			const int got = decoder.decode_frames(2048, true);
			REQUIRE(got == 2048);
			looped += got;
		}
		CHECK(looped == 12 * 2048);
		CHECK_FALSE(decoder.eof_reached);
	}
}

TEST_CASE("SoftwareMixer sanitizes non-finite stream samples/volume and clears looping at EOF")
{
	detail::SoftwareMixer mixer;
	const int stream = mixer.add_stream(16);
	mixer.play_stream(stream, true, std::numeric_limits<float>::quiet_NaN());
	const std::uint64_t generation = mixer.stream_generation(stream);

	const float bad_frames[4] = {
		std::numeric_limits<float>::quiet_NaN(), 0.5f,
		std::numeric_limits<float>::infinity(), -0.5f
	};
	mixer.push_stream_frames(stream, bad_frames, 2, true, generation);

	std::array<float, 8> out{};
	mixer.mix(out.data(), 4);
	for (const float sample : out)
	{
		CHECK(std::isfinite(sample));
		CHECK(sample == doctest::Approx(0.0f));
	}
	CHECK(mixer.stream_state(stream) == SoundState::stopped);
	CHECK_FALSE(mixer.is_stream_looping(stream));
}

TEST_CASE("SDL3 AudioDevice supports wave_count, close_wave_bank, destroy_voice, unlocked, and idempotent close")
{
	AudioDevice device;
	CHECK(device.unlocked());
	WaveData wave;
	wave.name = "ping";
	wave.sample_rate = 48000;
	wave.channels = 1;
	wave.samples.resize(16, 0);
	WaveBankData data;
	data.name = "teardown_bank";
	data.waves.push_back(std::move(wave));
	const AudioDevice::WaveBankHandle bank = device.open_memory_bank(std::move(data));
	CHECK(device.wave_count(bank) == 1u);
	const AudioDevice::VoiceHandle voice = device.create_voice(bank, 0);
	device.play_voice(voice, true, 0.5f, 0.0f, 0.0f);
	device.stop_voice(voice, false);
	device.destroy_voice(voice);
	device.destroy_voice(voice);
	CHECK_THROWS_AS(device.voice_state(voice), std::out_of_range);
	device.close_wave_bank(bank);
	device.close_wave_bank(bank);
	CHECK_THROWS_AS(device.wave_count(bank), std::out_of_range);

	const AudioDevice::StreamHandle stream = AudioDevice::StreamHandle();
	CHECK_THROWS_AS(device.close_music_stream(stream), std::out_of_range);
}
