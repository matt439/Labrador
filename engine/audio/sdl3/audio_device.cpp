#include "engine/audio/audio_device.h"
#include "engine/audio/sdl3/device_recovery.h"
#include "engine/audio/sdl3/mixer.h"
#include "engine/audio/sdl3/stream_decoder.h"
#include "engine/audio/wave_data.h"
#include "engine/audio/wave_data_checks.h"
#include "engine/audio/wave_tables.h"

#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_init.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace labrador
{
	namespace
	{
		detail::MixerBank build_mixer_bank(WaveBankData& data,
			std::vector<std::string>& names,
			const std::string* source_path = nullptr)
		{
			detail::MixerBank bank;
			bank.waves.reserve(data.waves.size());
			names.reserve(data.waves.size());
			for (WaveData& wave : data.waves)
			{
				const std::size_t channel_count =
					static_cast<std::size_t>(wave.channels);
				const std::size_t frames = channel_count > 0
					? wave.samples.size() / channel_count : 0u;
				if (source_path != nullptr)
				{
					const std::string prefix = *source_path + ": wave '" +
						wave.name + "' ";
					if (wave.channels != 1 && wave.channels != 2)
					{
						throw std::runtime_error(
							prefix + "must have 1 or 2 channels.");
					}
					if (wave.sample_rate <= 0)
					{
						throw std::runtime_error(
							prefix + "must have a positive sample rate.");
					}
					if (wave.samples.empty() ||
						wave.samples.size() % channel_count != 0)
					{
						throw std::runtime_error(
							prefix + "must contain nonempty whole interleaved frames.");
					}
					if (!detail::portable_pcm_size_fits(wave.samples.size(), frames))
					{
						throw std::runtime_error(
							prefix + "exceeds portable PCM limits.");
					}
					if (wave.loop_length > 0 &&
						(static_cast<std::size_t>(wave.loop_start) >= frames ||
							static_cast<std::size_t>(wave.loop_length) >
								frames - static_cast<std::size_t>(wave.loop_start)))
					{
						throw std::runtime_error(
							prefix + "loop region is outside the wave.");
					}
				}

				detail::MixerWave entry;
				entry.channels = wave.channels;
				entry.sample_rate = wave.sample_rate;
				entry.frame_count = static_cast<int>(frames);
				if (wave.loop_length > 0)
				{
					entry.loop_start = wave.loop_start;
					entry.loop_end = wave.loop_start + wave.loop_length;
				}
				else
				{
					entry.loop_start = 0;
					entry.loop_end = entry.frame_count;
				}
				entry.samples = std::move(wave.samples);
				names.push_back(std::move(wave.name));
				bank.waves.push_back(std::move(entry));
			}
			return bank;
		}
	}

	struct AudioDevice::Impl
	{
		static constexpr int stream_ring_frames = 24000;

		bool audio_initialized = false;
		SDL_AudioStream* stream = nullptr;
		mutable std::mutex mutex;
		detail::WaveTables tables;
		detail::SoftwareMixer mixer;
		std::vector<std::unique_ptr<detail::StreamDecoder>> stream_decoders;
		detail::DeviceRecovery recovery;

		void check_stream_index(StreamHandle handle) const
		{
			static_cast<void>(detail::check_stream_handle(handle,
				this->stream_decoders.size()));
		}

		void check_stream(StreamHandle handle) const
		{
			this->check_stream_index(handle);
			if (this->stream_decoders[static_cast<std::size_t>(handle.index())]->closed)
			{
				throw std::out_of_range(
					"AudioDevice stream handle has been closed.");
			}
		}

		void refill_stream(int index, std::uint64_t expected_generation)
		{
			detail::StreamDecoder& entry =
				*this->stream_decoders[static_cast<std::size_t>(index)];
			if (entry.closed)
			{
				return;
			}

			int writable = 0;
			bool looping = false;
			{
				const std::lock_guard<std::mutex> lock(this->mutex);
				if (this->mixer.stream_state(index) != SoundState::playing ||
					this->mixer.stream_generation(index) != expected_generation)
				{
					return;
				}
				writable = this->mixer.stream_writable_frames(index);
				looping = this->mixer.is_stream_looping(index);
			}

			if (writable < detail::StreamDecoder::chunk_frames ||
				entry.eof_reached)
			{
				return;
			}

			const int produced = entry.decode_frames(writable, looping);

			const std::lock_guard<std::mutex> lock(this->mutex);
			this->mixer.push_stream_frames(index,
				entry.output_scratch.empty() ? nullptr : entry.output_scratch.data(),
				produced, entry.eof_reached, expected_generation);
		}

		~Impl()
		{
			// Destroy the audio stream without holding mutex so the SDL3
			// playback callback can drain and exit without deadlocking.
			if (this->stream != nullptr)
			{
				SDL_DestroyAudioStream(this->stream);
				this->stream = nullptr;
			}
			if (this->audio_initialized)
			{
				SDL_QuitSubSystem(SDL_INIT_AUDIO);
				this->audio_initialized = false;
				if (SDL_WasInit(0u) == 0u)
				{
					SDL_Quit();
				}
			}
		}

		static void SDLCALL audio_callback(void* userdata,
			SDL_AudioStream* stream, int additional_amount, int /*total_amount*/)
		{
			if (userdata == nullptr || stream == nullptr || additional_amount <= 0)
			{
				return;
			}

			Impl* const impl = static_cast<Impl*>(userdata);
			constexpr int frame_bytes =
				detail::mixer_channels * static_cast<int>(sizeof(float));
			int remaining_frames =
				(additional_amount + frame_bytes - 1) / frame_bytes;
			constexpr int chunk_frames = 512;
			float buffer[chunk_frames * detail::mixer_channels];

			while (remaining_frames > 0)
			{
				const int frames = std::min(remaining_frames, chunk_frames);
				{
					const std::lock_guard<std::mutex> lock(impl->mutex);
					impl->mixer.mix(buffer, frames);
				}
				if (!SDL_PutAudioStreamData(stream, buffer, frames * frame_bytes))
				{
					break;
				}
				remaining_frames -= frames;
			}
		}

		bool open_stream(bool resume_if_active = true)
		{
			if (!this->audio_initialized)
			{
				this->audio_initialized = SDL_InitSubSystem(SDL_INIT_AUDIO);
				if (!this->audio_initialized)
				{
					return false;
				}
			}

			SDL_AudioSpec spec = {};
			spec.format = SDL_AUDIO_F32;
			spec.channels = detail::mixer_channels;
			spec.freq = detail::mixer_sample_rate;

			this->stream = SDL_OpenAudioDeviceStream(
				SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &Impl::audio_callback,
				this);
			if (this->stream == nullptr)
			{
				return false;
			}
			if (resume_if_active && !this->recovery.suspended())
			{
				if (!SDL_ResumeAudioStreamDevice(this->stream))
				{
					SDL_DestroyAudioStream(this->stream);
					this->stream = nullptr;
					return false;
				}
			}
			return true;
		}
	};

	namespace
	{
		struct SdlOutputAdapter
		{
			AudioDevice::Impl* impl = nullptr;

			bool update() const
			{
				return this->impl->stream != nullptr &&
					SDL_GetAudioStreamDevice(this->impl->stream) != 0 &&
					(this->impl->recovery.suspended() ||
						!SDL_AudioStreamDevicePaused(this->impl->stream));
			}

			bool reset() const
			{
				if (this->impl->stream != nullptr)
				{
					SDL_DestroyAudioStream(this->impl->stream);
					this->impl->stream = nullptr;
				}
				if (!this->impl->open_stream(false))
				{
					return false;
				}
				{
					const std::lock_guard<std::mutex> lock(this->impl->mutex);
					this->impl->mixer.reset_playback();
				}
				if (!this->impl->recovery.suspended())
				{
					if (!SDL_ResumeAudioStreamDevice(this->impl->stream))
					{
						SDL_DestroyAudioStream(this->impl->stream);
						this->impl->stream = nullptr;
						return false;
					}
				}
				return true;
			}
		};
	}

	AudioDevice::AudioDevice() : impl_(std::make_unique<Impl>())
	{
		// Silent mode when no output endpoint is available; update() retries
		// through DeviceRecovery without failing construction.
		static_cast<void>(this->impl_->open_stream());
	}

	AudioDevice::~AudioDevice() = default;
	AudioDevice::AudioDevice(AudioDevice&&) noexcept = default;
	AudioDevice& AudioDevice::operator=(AudioDevice&&) noexcept = default;

	AudioDevice::WaveBankHandle AudioDevice::open_wave_bank(
		const std::string& directory, const std::string& name,
		const std::vector<std::string>& wave_names)
	{
		const std::string path = detail::container_path(directory, name);
		WaveBankData decoded = detail::open_validated_xwb(path, wave_names);

		std::vector<std::string> names;
		detail::MixerBank bank = build_mixer_bank(decoded, names, &path);

		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		this->impl_->tables.reserve_bank();
		this->impl_->mixer.reserve_bank();
		const WaveBankHandle handle =
			this->impl_->tables.add_bank(std::move(names));
		std::ignore = this->impl_->mixer.add_bank(std::move(bank));
		return handle;
	}

	AudioDevice::WaveBankHandle AudioDevice::open_memory_bank(WaveBankData data)
	{
		detail::validate_wave_bank_data(data);

		std::vector<std::string> names;
		detail::MixerBank bank = build_mixer_bank(data, names);

		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		this->impl_->tables.reserve_bank();
		this->impl_->mixer.reserve_bank();
		const WaveBankHandle handle =
			this->impl_->tables.add_bank(std::move(names));
		std::ignore = this->impl_->mixer.add_bank(std::move(bank));
		return handle;
	}

	int AudioDevice::wave_index(WaveBankHandle bank,
		const std::string& wave_name) const
	{
		return this->impl_->tables.wave_index(bank, wave_name);
	}

	int AudioDevice::wave_count(WaveBankHandle bank) const
	{
		return this->impl_->tables.wave_count(bank);
	}

	void AudioDevice::close_wave_bank(WaveBankHandle bank) const
	{
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		if (this->impl_->tables.close_bank(bank))
		{
			this->impl_->mixer.close_bank(bank.index());
		}
	}

	AudioDevice::VoiceHandle AudioDevice::create_voice(WaveBankHandle bank,
		int wave_index)
	{
		this->impl_->tables.check_voice_wave(bank, wave_index);
		this->impl_->tables.reserve_voice();
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		this->impl_->mixer.reserve_voice();
		const int table_index = this->impl_->tables.add_voice(detail::VoiceRecord{
			bank, wave_index, SoundState::stopped, false });
		std::ignore = this->impl_->mixer.add_voice(bank.index(), wave_index);
		return VoiceHandle(table_index);
	}

	void AudioDevice::destroy_voice(VoiceHandle voice) const
	{
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		if (this->impl_->tables.close_voice(voice))
		{
			this->impl_->mixer.destroy_voice(voice.index());
		}
	}

	void AudioDevice::play_wave(WaveBankHandle bank, int wave_index,
		float volume, float pitch, float pan) const
	{
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		this->impl_->tables.check_played_wave(bank, wave_index);
		this->impl_->mixer.play_one_shot(bank.index(), wave_index, volume,
			pitch, pan);
	}

	void AudioDevice::play_voice(VoiceHandle voice, bool loop, float volume,
		float pitch, float pan) const
	{
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		std::ignore = this->impl_->tables.voice(voice);
		this->impl_->mixer.play_voice(voice.index(), loop, volume, pitch, pan);
	}

	void AudioDevice::stop_voice(VoiceHandle voice, bool immediate) const
	{
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		std::ignore = this->impl_->tables.voice(voice);
		this->impl_->mixer.stop_voice(voice.index(), immediate);
	}

	void AudioDevice::pause_voice(VoiceHandle voice) const
	{
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		std::ignore = this->impl_->tables.voice(voice);
		this->impl_->mixer.pause_voice(voice.index());
	}

	void AudioDevice::resume_voice(VoiceHandle voice) const
	{
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		std::ignore = this->impl_->tables.voice(voice);
		this->impl_->mixer.resume_voice(voice.index());
	}

	void AudioDevice::set_voice_volume(VoiceHandle voice, float volume) const
	{
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		std::ignore = this->impl_->tables.voice(voice);
		this->impl_->mixer.set_voice_volume(voice.index(), volume);
	}

	void AudioDevice::set_voice_pitch(VoiceHandle voice, float pitch) const
	{
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		std::ignore = this->impl_->tables.voice(voice);
		this->impl_->mixer.set_voice_pitch(voice.index(), pitch);
	}

	void AudioDevice::set_voice_pan(VoiceHandle voice, float pan) const
	{
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		std::ignore = this->impl_->tables.voice(voice);
		this->impl_->mixer.set_voice_pan(voice.index(), pan);
	}

	SoundState AudioDevice::voice_state(VoiceHandle voice) const
	{
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		std::ignore = this->impl_->tables.voice(voice);
		return this->impl_->mixer.voice_state(voice.index());
	}

	bool AudioDevice::is_voice_looping(VoiceHandle voice) const
	{
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		std::ignore = this->impl_->tables.voice(voice);
		return this->impl_->mixer.is_voice_looping(voice.index());
	}

	AudioDevice::StreamHandle AudioDevice::open_music_stream(
		const std::string& path)
	{
		detail::OggVorbisStream decoded =
			detail::OggVorbisStream::open_file(path);
		std::unique_ptr<detail::StreamDecoder> entry =
			std::make_unique<detail::StreamDecoder>();
		entry->initialize(std::move(decoded), Impl::stream_ring_frames);
		// Preallocate and zero-fill the ring outside the audio-thread mutex.
		std::vector<float> ring(
			static_cast<std::size_t>(Impl::stream_ring_frames) *
			static_cast<std::size_t>(detail::mixer_channels), 0.0f);

		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		this->impl_->mixer.reserve_stream();
		this->impl_->stream_decoders.reserve(
			this->impl_->stream_decoders.size() + 1u);
		const int index = this->impl_->mixer.add_stream_with_ring(
			std::move(ring), Impl::stream_ring_frames);
		this->impl_->stream_decoders.push_back(std::move(entry));
		return StreamHandle(index);
	}

	void AudioDevice::close_music_stream(StreamHandle stream) const
	{
		this->impl_->check_stream_index(stream);
		detail::StreamDecoder& entry =
			*this->impl_->stream_decoders[static_cast<std::size_t>(stream.index())];
		{
			const std::lock_guard<std::mutex> lock(this->impl_->mutex);
			this->impl_->mixer.close_stream(stream.index());
			entry.closed = true;
		}
		entry.release();
	}

	void AudioDevice::play_stream(StreamHandle stream, bool loop,
		float volume) const
	{
		bool started_fresh = false;
		bool resumed_from_pause = false;
		std::uint64_t generation = 0;
		{
			const std::lock_guard<std::mutex> lock(this->impl_->mutex);
			this->impl_->check_stream(stream);
			const SoundState state =
				this->impl_->mixer.stream_state(stream.index());
			started_fresh = state == SoundState::stopped;
			if (!started_fresh)
			{
				resumed_from_pause = state == SoundState::paused;
				this->impl_->mixer.play_stream(stream.index(), loop, volume);
				generation =
					this->impl_->mixer.stream_generation(stream.index());
			}
		}
		if (!started_fresh)
		{
			if (resumed_from_pause)
			{
				this->impl_->refill_stream(stream.index(), generation);
			}
			return;
		}

		// Rewind before transitioning the mixer slot to playing so a rewind
		// failure leaves the stream stopped instead of wedged without EOF.
		detail::StreamDecoder& entry =
			*this->impl_->stream_decoders[
				static_cast<std::size_t>(stream.index())];
		entry.reset_stream_state();
		if (!entry.decoder.rewind())
		{
			entry.eof_reached = true;
			entry.source_eof = true;
			const std::lock_guard<std::mutex> lock(this->impl_->mutex);
			this->impl_->check_stream(stream);
			this->impl_->mixer.stop_stream(stream.index());
			return;
		}

		{
			const std::lock_guard<std::mutex> lock(this->impl_->mutex);
			this->impl_->check_stream(stream);
			this->impl_->mixer.play_stream(stream.index(), loop, volume);
			generation = this->impl_->mixer.stream_generation(stream.index());
		}
		this->impl_->refill_stream(stream.index(), generation);
	}

	void AudioDevice::stop_stream(StreamHandle stream) const
	{
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		this->impl_->check_stream(stream);
		this->impl_->mixer.stop_stream(stream.index());
	}

	void AudioDevice::pause_stream(StreamHandle stream) const
	{
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		this->impl_->check_stream(stream);
		this->impl_->mixer.pause_stream(stream.index());
	}

	void AudioDevice::resume_stream(StreamHandle stream) const
	{
		std::uint64_t generation = 0;
		{
			const std::lock_guard<std::mutex> lock(this->impl_->mutex);
			this->impl_->check_stream(stream);
			this->impl_->mixer.resume_stream(stream.index());
			generation = this->impl_->mixer.stream_generation(stream.index());
		}
		this->impl_->refill_stream(stream.index(), generation);
	}

	void AudioDevice::set_stream_volume(StreamHandle stream, float volume) const
	{
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		this->impl_->check_stream(stream);
		this->impl_->mixer.set_stream_volume(stream.index(), volume);
	}

	SoundState AudioDevice::stream_state(StreamHandle stream) const
	{
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		this->impl_->check_stream(stream);
		return this->impl_->mixer.stream_state(stream.index());
	}

	bool AudioDevice::is_stream_looping(StreamHandle stream) const
	{
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		this->impl_->check_stream(stream);
		return this->impl_->mixer.is_stream_looping(stream.index());
	}

	void AudioDevice::update()
	{
		SdlOutputAdapter adapter{ this->impl_.get() };
		this->impl_->recovery.update(adapter,
			detail::DeviceRecovery::Clock::now());

		std::size_t stream_count = 0;
		{
			const std::lock_guard<std::mutex> lock(this->impl_->mutex);
			stream_count = this->impl_->stream_decoders.size();
		}
		for (std::size_t i = 0; i < stream_count; ++i)
		{
			if (this->impl_->stream_decoders[i]->closed)
			{
				continue;
			}
			const int index = static_cast<int>(i);
			bool playing = false;
			std::uint64_t generation = 0;
			{
				const std::lock_guard<std::mutex> lock(this->impl_->mutex);
				playing =
					this->impl_->mixer.stream_state(index) ==
						SoundState::playing;
				generation = this->impl_->mixer.stream_generation(index);
			}
			if (playing)
			{
				this->impl_->refill_stream(index, generation);
			}
		}
	}

	void AudioDevice::suspend()
	{
		this->impl_->recovery.suspend();
		{
			const std::lock_guard<std::mutex> lock(this->impl_->mutex);
			this->impl_->mixer.suspend();
		}
		if (this->impl_->stream != nullptr)
		{
			static_cast<void>(SDL_PauseAudioStreamDevice(this->impl_->stream));
		}
	}

	void AudioDevice::resume()
	{
		{
			const std::lock_guard<std::mutex> lock(this->impl_->mutex);
			this->impl_->mixer.resume();
		}
		if (this->impl_->stream != nullptr)
		{
			if (!SDL_ResumeAudioStreamDevice(this->impl_->stream))
			{
				SDL_DestroyAudioStream(this->impl_->stream);
				this->impl_->stream = nullptr;
			}
		}
		this->impl_->recovery.resume();
	}

	bool AudioDevice::unlocked() const
	{
		return true;
	}
}
