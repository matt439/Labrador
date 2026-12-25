#pragma once

#include "engine/audio/audio_device.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace labrador::detail
{
	inline constexpr int mixer_sample_rate = 48000;
	inline constexpr int mixer_channels = 2;
	inline constexpr std::size_t max_one_shots = 64;

	struct MixerWave
	{
		std::vector<int16_t> samples;
		int channels = 1;
		int sample_rate = mixer_sample_rate;
		int frame_count = 0;
		int loop_start = 0;
		int loop_end = 0;
	};

	struct MixerBank
	{
		std::vector<MixerWave> waves;
	};

	// Pure headless stereo 48 kHz floating-point software mixer behind the
	// SDL3 audio backend. Keeps no SDL types or handles so tests can drive
	// it deterministically without an audio endpoint.
	class SoftwareMixer
	{
	public:
		void reserve_bank();
		int add_bank(MixerBank bank);
		void close_bank(int bank_index);
		void reserve_voice();
		int add_voice(int bank_index, int wave_index);
		void destroy_voice(int voice_index);

		void play_one_shot(int bank_index, int wave_index, float volume,
			float pitch, float pan);

		void play_voice(int voice_index, bool loop, float volume, float pitch,
			float pan);
		void stop_voice(int voice_index, bool immediate);
		void pause_voice(int voice_index);
		void resume_voice(int voice_index);
		void set_voice_volume(int voice_index, float volume);
		void set_voice_pitch(int voice_index, float pitch);
		void set_voice_pan(int voice_index, float pan);

		SoundState voice_state(int voice_index) const;
		bool is_voice_looping(int voice_index) const;

		void reserve_stream();
		int add_stream(int ring_capacity_frames = 24000);
		int add_stream_with_ring(std::vector<float> ring,
			int ring_capacity_frames);
		void close_stream(int stream_index);
		void play_stream(int stream_index, bool loop, float volume);
		void stop_stream(int stream_index);
		void pause_stream(int stream_index);
		void resume_stream(int stream_index);
		void set_stream_volume(int stream_index, float volume);
		SoundState stream_state(int stream_index) const;
		bool is_stream_looping(int stream_index) const;
		int stream_writable_frames(int stream_index) const;
		std::uint64_t stream_generation(int stream_index) const;
		void push_stream_frames(int stream_index,
			const float* interleaved_stereo, int frame_count,
			bool reached_eof, std::uint64_t expected_generation);

		void suspend();
		void resume();
		bool suspended() const noexcept;

		void reset_playback();

		void mix(float* interleaved_stereo, int output_frames);

	private:
		struct Voice
		{
			int bank_index = -1;
			int wave_index = -1;
			SoundState state = SoundState::stopped;
			bool looping = false;
			bool closed = false;
			double cursor = 0.0;
			float volume = 1.0f;
			float pitch = 0.0f;
			float pan = 0.0f;
		};

		struct OneShot
		{
			bool active = false;
			std::uint64_t generation = 0;
			int bank_index = -1;
			int wave_index = -1;
			double cursor = 0.0;
			float volume = 1.0f;
			float pitch = 0.0f;
			float pan = 0.0f;
		};

		struct StreamSlot
		{
			SoundState state = SoundState::stopped;
			bool looping = false;
			bool eof_reached = false;
			bool closed = false;
			float volume = 1.0f;
			std::uint64_t generation = 0;
			int capacity_frames = 0;
			int read_frame = 0;
			int buffered_frames = 0;
			std::vector<float> ring;
		};

		void mix_source(const MixerWave& wave, double& cursor, bool looping,
			float volume, float pitch, float pan, float* interleaved_stereo,
			int output_frames, bool& finished) const;

		std::vector<MixerBank> banks_;
		std::vector<Voice> voices_;
		std::vector<StreamSlot> streams_;
		std::array<OneShot, max_one_shots> one_shots_ = {};
		std::uint64_t next_generation_ = 1;
		bool suspended_ = false;
	};
}
