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

	int SoftwareMixer::add_voice(int bank_index, int wave_index)
	{
		Voice voice;
		voice.bank_index = bank_index;
		voice.wave_index = wave_index;
		this->voices_.push_back(voice);
		return static_cast<int>(this->voices_.size()) - 1;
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
			voice.state = SoundState::stopped;
			voice.looping = false;
			voice.cursor = 0.0;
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
			if (voice.state != SoundState::playing)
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

		for (std::size_t i = 0; i < total_samples; ++i)
		{
			interleaved_stereo[i] =
				std::clamp(interleaved_stereo[i], -1.0f, 1.0f);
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

		const double step =
			(static_cast<double>(wave.sample_rate) /
				static_cast<double>(mixer_sample_rate)) *
			std::exp2(static_cast<double>(pitch));
		const float left_gain = volume * std::clamp(1.0f - pan, 0.0f, 1.0f);
		const float right_gain = volume * std::clamp(1.0f + pan, 0.0f, 1.0f);
		const bool has_loop = looping && wave.loop_end > wave.loop_start;
		const double loop_length =
			static_cast<double>(wave.loop_end - wave.loop_start);
		const double frame_limit = static_cast<double>(wave.frame_count);
		const double loop_end_d = static_cast<double>(wave.loop_end);

		for (int i = 0; i < output_frames; ++i)
		{
			if (has_loop)
			{
				while (cursor >= loop_end_d)
				{
					cursor -= loop_length;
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
