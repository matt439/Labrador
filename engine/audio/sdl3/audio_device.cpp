#include "engine/audio/audio_device.h"
#include "engine/audio/ogg_vorbis_stream.h"
#include "engine/audio/sdl3/device_recovery.h"
#include "engine/audio/sdl3/mixer.h"
#include "engine/audio/wave_data.h"
#include "engine/audio/wave_data_checks.h"
#include "engine/audio/wave_tables.h"
#include "engine/audio/xwb_file.h"

#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_init.h>

#include <algorithm>
#include <cmath>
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
				if (wave.channels != 1 && wave.channels != 2)
				{
					throw std::invalid_argument(
						"AudioDevice: wave '" + wave.name +
						"' must have 1 or 2 channels.");
				}
				if (wave.sample_rate <= 0)
				{
					throw std::invalid_argument(
						"AudioDevice: wave '" + wave.name +
						"' must have a positive sample rate.");
				}
				const std::size_t channel_count =
					static_cast<std::size_t>(wave.channels);
				if (wave.samples.empty() || wave.samples.size() % channel_count != 0)
				{
					throw std::invalid_argument(
						"AudioDevice: wave '" + wave.name +
						"' must contain nonempty whole interleaved frames.");
				}
				const std::size_t frames = wave.samples.size() / channel_count;
				if (!detail::portable_pcm_size_fits(wave.samples.size(), frames))
				{
					throw std::invalid_argument(
						"AudioDevice: wave '" + wave.name +
						"' exceeds portable PCM limits.");
				}
				if (wave.loop_length > 0 &&
					(static_cast<std::size_t>(wave.loop_start) >= frames ||
						static_cast<std::size_t>(wave.loop_length) >
							frames - static_cast<std::size_t>(wave.loop_start)))
				{
					throw std::invalid_argument(
						"AudioDevice: wave '" + wave.name +
						"' loop region is outside the wave.");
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
		struct StreamDecoder
		{
			detail::OggVorbisStream decoder;
			int source_rate = detail::mixer_sample_rate;
			double resample_phase = 0.0;
			bool eof_reached = false;
			std::mutex decode_mutex;
		};

		bool audio_initialized = false;
		SDL_AudioStream* stream = nullptr;
		mutable std::mutex mutex;
		WaveTables tables;
		detail::SoftwareMixer mixer;
		std::vector<std::unique_ptr<StreamDecoder>> stream_decoders;
		detail::DeviceRecovery recovery;

		void check_stream(StreamHandle handle) const
		{
			if (!handle.valid() ||
				static_cast<std::size_t>(handle.index()) >=
					this->stream_decoders.size())
			{
				throw std::out_of_range(
					"AudioDevice stream handle is out of range.");
			}
		}

		void refill_stream(int index, std::uint64_t expected_generation)
		{
			StreamDecoder& entry =
				*this->stream_decoders[static_cast<std::size_t>(index)];
			const std::lock_guard<std::mutex> decode_lock(entry.decode_mutex);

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

			if (writable < 2048 || entry.eof_reached)
			{
				return;
			}

			constexpr int chunk_frames = 2048;
			std::vector<float> decoded(
				static_cast<std::size_t>(chunk_frames) * 2u, 0.0f);
			std::vector<float> output;
			output.reserve(static_cast<std::size_t>(writable) * 2u);

			int produced = 0;
			const double ratio = static_cast<double>(entry.source_rate) /
				static_cast<double>(detail::mixer_sample_rate);

			while (produced < writable && !entry.eof_reached)
			{
				const int want_out = std::min(writable - produced, chunk_frames);
				if (entry.source_rate == detail::mixer_sample_rate)
				{
					int got = entry.decoder.read_interleaved_stereo_float(
						decoded.data(), want_out);
					if (got == 0)
					{
						if (looping)
						{
							entry.decoder.rewind();
							got = entry.decoder.read_interleaved_stereo_float(
								decoded.data(), want_out);
							if (got == 0)
							{
								entry.eof_reached = true;
								break;
							}
						}
						else
						{
							entry.eof_reached = true;
							break;
						}
					}
					output.insert(output.end(), decoded.begin(),
						decoded.begin() + static_cast<std::ptrdiff_t>(got) * 2);
					produced += got;
				}
				else
				{
					const int want_src = std::max(2,
						std::min(chunk_frames,
							static_cast<int>(std::ceil(
								static_cast<double>(want_out) * ratio)) + 2));
					int got = entry.decoder.read_interleaved_stereo_float(
						decoded.data(), want_src);
					if (got == 0)
					{
						if (looping)
						{
							entry.decoder.rewind();
							entry.resample_phase = 0.0;
							got = entry.decoder.read_interleaved_stereo_float(
								decoded.data(), want_src);
							if (got == 0)
							{
								entry.eof_reached = true;
								break;
							}
						}
						else
						{
							entry.eof_reached = true;
							break;
						}
					}

					double pos = entry.resample_phase;
					while (produced < writable &&
						pos < static_cast<double>(got))
					{
						const int i0 = static_cast<int>(pos);
						const int i1 = std::min(i0 + 1, got - 1);
						const float frac =
							static_cast<float>(pos - static_cast<double>(i0));
						const std::size_t off0 =
							static_cast<std::size_t>(i0) * 2u;
						const std::size_t off1 =
							static_cast<std::size_t>(i1) * 2u;
						const float l = decoded[off0] +
							(decoded[off1] - decoded[off0]) * frac;
						const float r = decoded[off0 + 1u] +
							(decoded[off1 + 1u] - decoded[off0 + 1u]) * frac;
						output.push_back(l);
						output.push_back(r);
						produced++;
						pos += ratio;
					}
					entry.resample_phase = pos - static_cast<double>(got);
					if (entry.resample_phase < 0.0)
					{
						entry.resample_phase = 0.0;
					}
				}
			}

			const std::lock_guard<std::mutex> lock(this->mutex);
			this->mixer.push_stream_frames(index,
				output.empty() ? nullptr : output.data(), produced,
				entry.eof_reached, expected_generation);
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

	AudioDevice::StreamHandle AudioDevice::open_music_stream(
		const std::string& path)
	{
		detail::OggVorbisStream decoded =
			detail::OggVorbisStream::open_file(path);
		auto entry = std::make_unique<Impl::StreamDecoder>();
		entry->source_rate = decoded.sample_rate();
		entry->decoder = std::move(decoded);

		const std::lock_guard<std::mutex> lock(this->impl_->mutex);
		const int index = this->impl_->mixer.add_stream();
		this->impl_->stream_decoders.push_back(std::move(entry));
		return StreamHandle(index);
	}

	void AudioDevice::play_stream(StreamHandle stream, bool loop,
		float volume) const
	{
		bool started_fresh = false;
		std::uint64_t generation = 0;
		{
			const std::lock_guard<std::mutex> lock(this->impl_->mutex);
			this->impl_->check_stream(stream);
			started_fresh =
				this->impl_->mixer.stream_state(stream.index()) ==
					SoundState::stopped;
			this->impl_->mixer.play_stream(stream.index(), loop, volume);
			generation = this->impl_->mixer.stream_generation(stream.index());
		}

		if (started_fresh)
		{
			Impl::StreamDecoder& entry =
				*this->impl_->stream_decoders[
					static_cast<std::size_t>(stream.index())];
			{
				const std::lock_guard<std::mutex> decode_lock(
					entry.decode_mutex);
				entry.decoder.rewind();
				entry.resample_phase = 0.0;
				entry.eof_reached = false;
			}
			this->impl_->refill_stream(stream.index(), generation);
		}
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
			static_cast<void>(SDL_ResumeAudioStreamDevice(this->impl_->stream));
		}
		this->impl_->recovery.resume();
	}
}
