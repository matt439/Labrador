#include "engine/audio/audio_device.h"
#include "engine/audio/sdl3/device_recovery.h"
#include "engine/audio/sdl3/mixer.h"
#include "engine/audio/wave_data.h"
#include "engine/audio/wave_data_checks.h"
#include "engine/audio/wave_tables.h"
#include "engine/audio/xwb_file.h"

#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_init.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <mutex>
#include <new>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace labrador
{
	namespace
	{
		std::string container_path(const std::string& directory,
			const std::string& name)
		{
			return directory + name + ".xwb";
		}

		detail::MixerBank build_mixer_bank(WaveBankData& data,
			std::vector<std::string>& names)
		{
			detail::MixerBank bank;
			bank.waves.reserve(data.waves.size());
			names.reserve(data.waves.size());
			for (WaveData& wave : data.waves)
			{
				detail::MixerWave entry;
				entry.channels = wave.channels;
				entry.sample_rate = wave.sample_rate;
				entry.frame_count = wave.channels > 0
					? static_cast<int>(wave.samples.size() /
						static_cast<std::size_t>(wave.channels))
					: 0;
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
		bool audio_initialized = false;
		SDL_AudioStream* stream = nullptr;
		mutable std::mutex mutex;
		WaveTables tables;
		detail::SoftwareMixer mixer;
		detail::DeviceRecovery recovery;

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

		bool open_stream()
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
			if (!this->recovery.suspended())
			{
				static_cast<void>(SDL_ResumeAudioStreamDevice(this->stream));
			}
			return true;
		}
	};

	namespace
	{
		struct SdlOutputAdapter
		{
			AudioDevice::Impl* impl = nullptr;

			bool Update() const
			{
				return this->impl->stream != nullptr &&
					SDL_GetAudioStreamDevice(this->impl->stream) != 0;
			}

			bool Reset() const
			{
				if (this->impl->stream != nullptr)
				{
					SDL_DestroyAudioStream(this->impl->stream);
					this->impl->stream = nullptr;
				}
				if (!this->impl->open_stream())
				{
					return false;
				}
				{
					const std::lock_guard<std::mutex> lock(this->impl->mutex);
					this->impl->mixer.reset_playback();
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
		const std::string path = container_path(directory, name);
		WaveBankData decoded;
		try
		{
			decoded = read_xwb_file(path);
		}
		catch (const std::bad_alloc&)
		{
			throw;
		}
		catch (const std::out_of_range& missing)
		{
			throw std::runtime_error("Failed to open wave bank: " + path +
				" (" + missing.what() + ")");
		}
		catch (const std::runtime_error& error)
		{
			throw std::runtime_error("Failed to open wave bank: " + path +
				" (" + error.what() + ")");
		}

		for (const std::string& wave_name : wave_names)
		{
			const std::vector<WaveData>::const_iterator found =
				std::find_if(decoded.waves.begin(), decoded.waves.end(),
					[&wave_name](const WaveData& wave)
					{
						return wave.name == wave_name;
					});
			if (found == decoded.waves.end())
			{
				throw std::out_of_range("Wave bank '" + path +
					"' has no wave named '" + wave_name + "'.");
			}
		}

		std::vector<std::string> names;
		detail::MixerBank bank = build_mixer_bank(decoded, names);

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
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		return this->impl_->tables.wave_index(bank, wave_name);
	}

	AudioDevice::VoiceHandle AudioDevice::create_voice(WaveBankHandle bank,
		int wave_index)
	{
		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		this->impl_->tables.check_voice_wave(bank, wave_index);
		const int table_index = this->impl_->tables.add_voice(VoiceRecord{
			bank, wave_index, SoundState::stopped, false });
		std::ignore = this->impl_->mixer.add_voice(bank.index(), wave_index);
		return VoiceHandle(table_index);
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

	void AudioDevice::update()
	{
		SdlOutputAdapter adapter{ this->impl_.get() };
		this->impl_->recovery.update(adapter,
			detail::DeviceRecovery::Clock::now());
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
			static_cast<void>(SDL_ResumeAudioStreamDevice(this->impl_->stream));
		}
		this->impl_->recovery.resume();
	}
}
