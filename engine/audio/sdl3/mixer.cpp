#include "engine/audio/sdl3/mixer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <utility>

namespace labrador::detail
{
	namespace
	{
		constexpr float pcm16_scale = 1.0f / 32768.0f;

		void sample_frame(const MixerWave& wave, int frame, float& left,
			float& right) noexcept
		{
			if (wave.channels == 2)
			{
				const std::size_t offset = static_cast<std::size_t>(frame) * 2u;
				left = static_cast<float>(wave.samples[offset]) * pcm16_scale;
				right = static_cast<float>(wave.samples[offset + 1u]) * pcm16_scale;
			}
			else
			{
				const float value =
					static_cast<float>(wave.samples[static_cast<std::size_t>(frame)]) *
					pcm16_scale;
				left = value;
				right = value;
			}
		}
	}

	void SoftwareMixer::reserve_bank()
	{
		if (this->banks_.size() >=
			static_cast<std::size_t>(std::numeric_limits<int>::max()))
		{
			throw std::length_error(
				"Audio mixer bank table exceeds the handle index range.");
		}
		this->banks_.reserve(this->banks_.size() + 1u);
	}

	int SoftwareMixer::add_bank(MixerBank bank)
	{
		this->banks_.push_back(std::move(bank));
		return static_cast<int>(this->banks_.size()) - 1;
	}

	void SoftwareMixer::close_bank(int bank_index)
	{
		for (OneShot& slot : this->one_shots_)
		{
			if (slot.active && slot.bank_index == bank_index)
			{
				slot.active = false;
			}
		}
		for (Voice& voice : this->voices_)
		{
			if (!voice.closed && voice.bank_index == bank_index)
			{
				voice.state = SoundState::stopped;
				voice.looping = false;
				voice.cursor = 0.0;
				voice.closed = true;
			}
		}
		MixerBank& bank = this->banks_[static_cast<std::size_t>(bank_index)];
		bank.waves.clear();
		bank.waves.shrink_to_fit();
	}

	void SoftwareMixer::reserve_voice()
	{
		if (this->voices_.size() >=
			static_cast<std::size_t>(std::numeric_limits<int>::max()))
		{
			throw std::length_error(
				"Audio mixer voice table exceeds the handle index range.");
		}
		this->voices_.reserve(this->voices_.size() + 1u);
	}

	int SoftwareMixer::add_voice(int bank_index, int wave_index)
	{
		Voice voice;
		voice.bank_index = bank_index;
		voice.wave_index = wave_index;
		this->voices_.push_back(voice);
		return static_cast<int>(this->voices_.size()) - 1;
	}

	void SoftwareMixer::destroy_voice(int voice_index)
	{
		Voice& voice = this->voices_[static_cast<std::size_t>(voice_index)];
		voice.state = SoundState::stopped;
		voice.looping = false;
		voice.cursor = 0.0;
		voice.closed = true;
	}

	void SoftwareMixer::play_one_shot(int bank_index, int wave_index,
		float volume, float pitch, float pan)
	{
		if (this->suspended_)
		{
			return;
		}

		OneShot* target = nullptr;
		for (OneShot& slot : this->one_shots_)
		{
			if (!slot.active)
			{
				target = &slot;
				break;
			}
			if (target == nullptr || slot.generation < target->generation)
			{
				target = &slot;
			}
		}

		target->active = true;
		target->generation = this->next_generation_++;
		target->bank_index = bank_index;
		target->wave_index = wave_index;
		target->cursor = 0.0;
		target->volume = volume;
		target->pitch = pitch;
		target->pan = pan;
	}

	void SoftwareMixer::play_voice(int voice_index, bool loop, float volume,
		float pitch, float pan)
	{
		Voice& voice = this->voices_[static_cast<std::size_t>(voice_index)];
		voice.volume = volume;
		voice.pitch = pitch;
		voice.pan = pan;

		if (voice.state == SoundState::paused)
		{
			voice.state = SoundState::playing;
		}
		else if (voice.state == SoundState::stopped)
		{
			voice.state = SoundState::playing;
			voice.looping = loop;
			voice.cursor = 0.0;
		}
	}

	void SoftwareMixer::stop_voice(int voice_index, bool immediate)
	{
		Voice& voice = this->voices_[static_cast<std::size_t>(voice_index)];
		if (immediate)
		{
			voice.state = SoundState::stopped;
			voice.cursor = 0.0;
		}
		else if (voice.looping)
		{
			voice.looping = false;
		}
	}

	void SoftwareMixer::pause_voice(int voice_index)
	{
		Voice& voice = this->voices_[static_cast<std::size_t>(voice_index)];
		if (voice.state == SoundState::playing)
		{
			voice.state = SoundState::paused;
		}
	}

	void SoftwareMixer::resume_voice(int voice_index)
	{
		Voice& voice = this->voices_[static_cast<std::size_t>(voice_index)];
		if (voice.state == SoundState::paused)
		{
			voice.state = SoundState::playing;
		}
	}

	void SoftwareMixer::set_voice_volume(int voice_index, float volume)
	{
		this->voices_[static_cast<std::size_t>(voice_index)].volume = volume;
	}

	void SoftwareMixer::set_voice_pitch(int voice_index, float pitch)
	{
		this->voices_[static_cast<std::size_t>(voice_index)].pitch = pitch;
	}

	void SoftwareMixer::set_voice_pan(int voice_index, float pan)
	{
		this->voices_[static_cast<std::size_t>(voice_index)].pan = pan;
	}

	SoundState SoftwareMixer::voice_state(int voice_index) const
	{
		return this->voices_[static_cast<std::size_t>(voice_index)].state;
	}

	bool SoftwareMixer::is_voice_looping(int voice_index) const
	{
		return this->voices_[static_cast<std::size_t>(voice_index)].looping;
	}

	void SoftwareMixer::reserve_stream()
	{
		if (this->streams_.size() >=
			static_cast<std::size_t>(std::numeric_limits<int>::max()))
		{
			throw std::length_error(
				"Audio mixer stream table exceeds the handle index range.");
		}
		this->streams_.reserve(this->streams_.size() + 1u);
	}

	int SoftwareMixer::add_stream(int ring_capacity_frames)
	{
		const int capacity = std::max(1, ring_capacity_frames);
		std::vector<float> ring(
			static_cast<std::size_t>(capacity) *
			static_cast<std::size_t>(mixer_channels), 0.0f);
		return this->add_stream_with_ring(std::move(ring), capacity);
	}

	int SoftwareMixer::add_stream_with_ring(std::vector<float> ring,
		int ring_capacity_frames)
	{
		StreamSlot slot;
		slot.capacity_frames = std::max(1, ring_capacity_frames);
		slot.ring = std::move(ring);
		this->streams_.push_back(std::move(slot));
		return static_cast<int>(this->streams_.size()) - 1;
	}

	void SoftwareMixer::close_stream(int stream_index)
	{
		StreamSlot& slot =
			this->streams_[static_cast<std::size_t>(stream_index)];
		slot.state = SoundState::stopped;
		slot.looping = false;
		slot.eof_reached = false;
		slot.closed = true;
		slot.read_frame = 0;
		slot.buffered_frames = 0;
		slot.capacity_frames = 0;
		slot.generation++;
		slot.ring.clear();
		slot.ring.shrink_to_fit();
	}

	void SoftwareMixer::play_stream(int stream_index, bool loop, float volume)
	{
		StreamSlot& slot =
			this->streams_[static_cast<std::size_t>(stream_index)];
		slot.volume = volume;
		if (slot.state == SoundState::paused)
		{
			slot.state = SoundState::playing;
		}
		else if (slot.state == SoundState::stopped)
		{
			slot.state = SoundState::playing;
			slot.looping = loop;
			slot.eof_reached = false;
			slot.read_frame = 0;
			slot.buffered_frames = 0;
			slot.generation++;
		}
	}

	void SoftwareMixer::stop_stream(int stream_index)
	{
		StreamSlot& slot =
			this->streams_[static_cast<std::size_t>(stream_index)];
		slot.state = SoundState::stopped;
		slot.looping = false;
		slot.eof_reached = false;
		slot.read_frame = 0;
		slot.buffered_frames = 0;
		slot.generation++;
	}

	void SoftwareMixer::pause_stream(int stream_index)
	{
		StreamSlot& slot =
			this->streams_[static_cast<std::size_t>(stream_index)];
		if (slot.state == SoundState::playing)
		{
			slot.state = SoundState::paused;
		}
	}

	void SoftwareMixer::resume_stream(int stream_index)
	{
		StreamSlot& slot =
			this->streams_[static_cast<std::size_t>(stream_index)];
		if (slot.state == SoundState::paused)
		{
			slot.state = SoundState::playing;
		}
	}

	void SoftwareMixer::set_stream_volume(int stream_index, float volume)
	{
		this->streams_[static_cast<std::size_t>(stream_index)].volume = volume;
	}

	SoundState SoftwareMixer::stream_state(int stream_index) const
	{
		return this->streams_[static_cast<std::size_t>(stream_index)].state;
	}

	bool SoftwareMixer::is_stream_looping(int stream_index) const
	{
		return this->streams_[static_cast<std::size_t>(stream_index)].looping;
	}

	int SoftwareMixer::stream_writable_frames(int stream_index) const
	{
		const StreamSlot& slot =
			this->streams_[static_cast<std::size_t>(stream_index)];
		return slot.capacity_frames - slot.buffered_frames;
	}

	std::uint64_t SoftwareMixer::stream_generation(int stream_index) const
	{
		return this->streams_[static_cast<std::size_t>(stream_index)].generation;
	}

	void SoftwareMixer::push_stream_frames(int stream_index,
		const float* interleaved_stereo, int frame_count, bool reached_eof,
		std::uint64_t expected_generation)
	{
		StreamSlot& slot =
			this->streams_[static_cast<std::size_t>(stream_index)];
		if (slot.generation != expected_generation ||
			slot.state == SoundState::stopped)
		{
			return;
		}

		const int writable = slot.capacity_frames - slot.buffered_frames;
		const int to_write = std::min(std::max(0, frame_count), writable);
		if (to_write > 0 && interleaved_stereo != nullptr)
		{
			int write_frame =
				(slot.read_frame + slot.buffered_frames) % slot.capacity_frames;
			for (int i = 0; i < to_write; ++i)
			{
				const std::size_t dst =
					static_cast<std::size_t>(write_frame) * 2u;
				const std::size_t src = static_cast<std::size_t>(i) * 2u;
				slot.ring[dst] = interleaved_stereo[src];
				slot.ring[dst + 1u] = interleaved_stereo[src + 1u];
				write_frame++;
				if (write_frame >= slot.capacity_frames)
				{
					write_frame = 0;
				}
			}
			slot.buffered_frames += to_write;
		}

		if (reached_eof)
		{
			slot.eof_reached = true;
			if (slot.buffered_frames == 0)
			{
				slot.state = SoundState::stopped;
				slot.looping = false;
				slot.eof_reached = false;
			}
		}
	}

	void SoftwareMixer::suspend()
	{
		this->suspended_ = true;
		for (OneShot& slot : this->one_shots_)
		{
			slot.active = false;
		}
	}

	void SoftwareMixer::resume()
	{
		this->suspended_ = false;
	}

	bool SoftwareMixer::suspended() const noexcept
	{
		return this->suspended_;
	}

	void SoftwareMixer::reset_playback()
	{
		for (OneShot& slot : this->one_shots_)
		{
			slot.active = false;
		}
		for (Voice& voice : this->voices_)
		{
			if (voice.closed)
			{
				continue;
			}
			voice.state = SoundState::stopped;
			voice.looping = false;
			voice.cursor = 0.0;
		}
		for (StreamSlot& slot : this->streams_)
		{
			if (slot.closed)
			{
				continue;
			}
			slot.state = SoundState::stopped;
			slot.looping = false;
			slot.eof_reached = false;
			slot.read_frame = 0;
			slot.buffered_frames = 0;
			slot.generation++;
		}
	}

	void SoftwareMixer::mix(float* interleaved_stereo, int output_frames)
	{
		if (interleaved_stereo == nullptr || output_frames <= 0)
		{
			return;
		}

		const std::size_t total_samples =
			static_cast<std::size_t>(output_frames) *
			static_cast<std::size_t>(mixer_channels);
		std::fill(interleaved_stereo, interleaved_stereo + total_samples, 0.0f);

		if (this->suspended_)
		{
			return;
		}

		for (OneShot& slot : this->one_shots_)
		{
			if (!slot.active)
			{
				continue;
			}
			const MixerWave& wave =
				this->banks_[static_cast<std::size_t>(slot.bank_index)]
					.waves[static_cast<std::size_t>(slot.wave_index)];
			bool finished = false;
			this->mix_source(wave, slot.cursor, false, slot.volume, slot.pitch,
				slot.pan, interleaved_stereo, output_frames, finished);
			if (finished)
			{
				slot.active = false;
			}
		}

		for (Voice& voice : this->voices_)
		{
			if (voice.closed || voice.state != SoundState::playing)
			{
				continue;
			}
			const MixerWave& wave =
				this->banks_[static_cast<std::size_t>(voice.bank_index)]
					.waves[static_cast<std::size_t>(voice.wave_index)];
			bool finished = false;
			this->mix_source(wave, voice.cursor, voice.looping, voice.volume,
				voice.pitch, voice.pan, interleaved_stereo, output_frames,
				finished);
			if (finished)
			{
				voice.state = SoundState::stopped;
				voice.cursor = 0.0;
			}
		}

		for (StreamSlot& slot : this->streams_)
		{
			if (slot.closed || slot.state != SoundState::playing)
			{
				continue;
			}
			const float safe_volume = std::isfinite(slot.volume)
				? std::clamp(slot.volume, 0.0f, 1.0f) : 0.0f;
			const int frames_to_mix = std::min(output_frames,
				slot.buffered_frames);
			for (int i = 0; i < frames_to_mix; ++i)
			{
				const std::size_t src =
					static_cast<std::size_t>(slot.read_frame) * 2u;
				const std::size_t dst = static_cast<std::size_t>(i) * 2u;
				const float left = slot.ring[src];
				const float right = slot.ring[src + 1u];
				if (std::isfinite(left))
				{
					interleaved_stereo[dst] += left * safe_volume;
				}
				if (std::isfinite(right))
				{
					interleaved_stereo[dst + 1u] += right * safe_volume;
				}
				slot.read_frame++;
				if (slot.read_frame >= slot.capacity_frames)
				{
					slot.read_frame = 0;
				}
			}
			slot.buffered_frames -= frames_to_mix;
			if (slot.buffered_frames == 0 && slot.eof_reached)
			{
				slot.state = SoundState::stopped;
				slot.looping = false;
				slot.eof_reached = false;
			}
		}

		for (std::size_t i = 0; i < total_samples; ++i)
		{
			const float sample = interleaved_stereo[i];
			interleaved_stereo[i] = std::isfinite(sample)
				? std::clamp(sample, -1.0f, 1.0f)
				: 0.0f;
		}
	}

	void SoftwareMixer::mix_source(const MixerWave& wave, double& cursor,
		bool looping, float volume, float pitch, float pan,
		float* interleaved_stereo, int output_frames, bool& finished) const
	{
		finished = false;
		if (wave.frame_count <= 0 || wave.samples.empty())
		{
			finished = true;
			return;
		}

		const float safe_volume = std::isfinite(volume)
			? std::clamp(volume, 0.0f, 1.0f) : 0.0f;
		const float safe_pitch = std::isfinite(pitch)
			? std::clamp(pitch, -10.0f, 10.0f) : 0.0f;
		const float safe_pan = std::isfinite(pan)
			? std::clamp(pan, -1.0f, 1.0f) : 0.0f;

		const double step =
			(static_cast<double>(wave.sample_rate) /
				static_cast<double>(mixer_sample_rate)) *
			std::exp2(static_cast<double>(safe_pitch));
		if (!std::isfinite(cursor) || !std::isfinite(step) || !(step > 0.0))
		{
			finished = true;
			return;
		}

		const float left_gain = safe_volume * std::clamp(1.0f - safe_pan, 0.0f, 1.0f);
		const float right_gain = safe_volume * std::clamp(1.0f + safe_pan, 0.0f, 1.0f);
		const bool has_loop = looping && wave.loop_end > wave.loop_start;
		const double loop_start_frame = static_cast<double>(wave.loop_start);
		const double loop_length =
			static_cast<double>(wave.loop_end - wave.loop_start);
		const double frame_limit = static_cast<double>(wave.frame_count);
		const double loop_end_frame = static_cast<double>(wave.loop_end);

		for (int i = 0; i < output_frames; ++i)
		{
			if (has_loop)
			{
				if (cursor >= loop_end_frame)
				{
					cursor = loop_start_frame +
						std::fmod(cursor - loop_start_frame, loop_length);
				}
			}
			else if (cursor >= frame_limit)
			{
				finished = true;
				break;
			}

			int frame0 = static_cast<int>(cursor);
			if (frame0 < 0)
			{
				frame0 = 0;
			}
			else if (frame0 >= wave.frame_count)
			{
				frame0 = wave.frame_count - 1;
			}

			int frame1 = frame0 + 1;
			if (has_loop && frame1 >= wave.loop_end)
			{
				frame1 = wave.loop_start;
			}
			else if (frame1 >= wave.frame_count)
			{
				frame1 = wave.frame_count - 1;
			}

			const float fraction =
				static_cast<float>(cursor - static_cast<double>(frame0));
			float left0 = 0.0f;
			float right0 = 0.0f;
			float left1 = 0.0f;
			float right1 = 0.0f;
			sample_frame(wave, frame0, left0, right0);
			sample_frame(wave, frame1, left1, right1);

			const float left = left0 + (left1 - left0) * fraction;
			const float right = right0 + (right1 - right0) * fraction;

			const std::size_t out_offset = static_cast<std::size_t>(i) * 2u;
			interleaved_stereo[out_offset] += left * left_gain;
			interleaved_stereo[out_offset + 1u] += right * right_gain;

			cursor += step;
			if (!has_loop && cursor >= frame_limit)
			{
				finished = true;
				break;
			}
		}
	}
}
