#include "engine/audio/audio_device.h"
#include "engine/audio/null/recording.h"
#include "engine/audio/ogg_vorbis_stream.h"
#include "engine/audio/wave_data_checks.h"
#include "engine/audio/wave_tables.h"

#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

// The null audio backend: everything the seam requires, and no audio API.
//
// THERE IS NO DEVICE, WHICH IS THE ENTIRE POINT. Nothing here opens hardware
// or plays sound, so it runs on a build machine, in a container, and on a
// runner with no sound card - which is what makes it the configuration that
// can assert what an object played rather than only that playing it did not
// throw. recording.h is what a test reads back; this file is the mechanism.
// open_wave_bank reads no container, while open_music_stream validates the
// `.ogg` file via detail::OggVorbisStream::open_file (matching how WAV assets
// are validated above the seam).
//
// A FILE BANK IS THE LIST OF NAMES IT WAS HANDED. audio_device.h explains why the
// list crosses at all: the definition JSON is content engine/assets/ parses,
// the container is not, and a backend with no container still has to be able to
// answer "which wave is that" so a misspelt name fails at load the way it does
// with audio present. It is the same shape as this tree's other null backend,
// where the engine decodes a .dds and render/null/ keeps the width and the
// height - the engine parses its own content and a backend keeps the minimum it
// needs to answer questions.
// In-memory banks also retain their owned PCM data for recording; they still
// have no mixer or playback clock.

namespace labrador
{
	// Each voice's state follows the audio seam's transition contract shared
	// with sdl3/ and webaudio/ (detail::VoiceRecord), because a model that
	// disagrees with the backends it stands in for is worse than no model at
	// all. recording.h names the transitions that cannot be reproduced here
	// and why.
	struct AudioDevice::Impl
	{
		struct StreamRecord
		{
			SoundState state = SoundState::stopped;
			bool looping = false;
			bool closed = false;
		};

		detail::WaveTables tables;
		std::vector<std::unique_ptr<WaveBankData>> memory_banks;
		std::vector<StreamRecord> streams;
		std::vector<RecordedSound> recording;
		bool suspended = false;

		detail::VoiceRecord& voice(VoiceHandle handle)
		{
			return this->tables.voice(handle);
		}

		StreamRecord& stream(StreamHandle handle)
		{
			const size_t index = detail::check_stream_handle(handle,
				this->streams.size());
			StreamRecord& record = this->streams[index];
			if (record.closed)
			{
				throw std::out_of_range(
					"AudioDevice stream handle has been closed.");
			}
			return record;
		}

		void record(const RecordedSound& call)
		{
			this->recording.push_back(call);
		}
	};

	AudioDevice::AudioDevice() : impl_(std::make_unique<Impl>())
	{

	}

	AudioDevice::~AudioDevice() = default;
	AudioDevice::AudioDevice(AudioDevice&&) noexcept = default;
	AudioDevice& AudioDevice::operator=(AudioDevice&&) noexcept = default;

	AudioDevice::WaveBankHandle AudioDevice::open_wave_bank(
		const std::string& directory, const std::string& name,
		const std::vector<std::string>& wave_names)
	{
		// The directory and the name are what a container would have been found
		// by, and there is no container. They are named rather than dropped
		// because the signature is the seam's and not this backend's - see
		// audio_device.h, where the two throws this one cannot make are also
		// documented as the caller's contract rather than as any backend's.
		std::ignore = directory;
		std::ignore = name;

		std::vector<std::string> names = wave_names;
		this->impl_->tables.reserve_bank();
		this->impl_->memory_banks.reserve(this->impl_->memory_banks.size() + 1);
		const WaveBankHandle handle = this->impl_->tables.add_bank(std::move(names));
		this->impl_->memory_banks.push_back(nullptr);
		return handle;
	}

	AudioDevice::WaveBankHandle AudioDevice::open_memory_bank(WaveBankData data)
	{
		detail::validate_wave_bank_data(data);
		std::vector<std::string> names;
		names.reserve(data.waves.size());
		for (const WaveData& wave : data.waves) names.push_back(wave.name);
		std::unique_ptr<WaveBankData> owned = std::make_unique<WaveBankData>(std::move(data));
		this->impl_->tables.reserve_bank();
		this->impl_->memory_banks.reserve(this->impl_->memory_banks.size() + 1);
		const WaveBankHandle handle = this->impl_->tables.add_bank(std::move(names));
		this->impl_->memory_banks.push_back(std::move(owned));
		return handle;
	}

	int AudioDevice::wave_index(WaveBankHandle bank,
		const std::string& wave_name) const
	{
		// A linear walk over a list a definition wrote by hand is load-time
		// work on a handful of names, and this backend is not where anybody
		// measures anything.
		return this->impl_->tables.wave_index(bank, wave_name);
	}

	int AudioDevice::wave_count(WaveBankHandle bank) const
	{
		return this->impl_->tables.wave_count(bank);
	}

	void AudioDevice::close_wave_bank(WaveBankHandle bank)
	{
		if (this->impl_->tables.close_bank(bank))
		{
			this->impl_->memory_banks[static_cast<size_t>(bank.index())].reset();
		}
	}

	AudioDevice::VoiceHandle AudioDevice::create_voice(WaveBankHandle bank,
		int wave_index)
	{
		this->impl_->tables.check_voice_wave(bank, wave_index);
		this->impl_->tables.reserve_voice();
		return VoiceHandle(this->impl_->tables.add_voice(detail::VoiceRecord{ bank,
			wave_index, SoundState::stopped, false }));
	}

	void AudioDevice::destroy_voice(VoiceHandle voice)
	{
		static_cast<void>(this->impl_->tables.close_voice(voice));
	}

	void AudioDevice::play_wave(WaveBankHandle bank, int wave_index,
		float volume, float pitch, float pan)
	{
		// The seam's bounds check, which every backend makes with this throw
		// rather than leaving it to its API. A wave index that came from
		// nowhere, or from another bank, fails here rather than being recorded
		// as fine.
		this->impl_->tables.check_played_wave(bank, wave_index);

		// A one-shot asked for while suspended is dropped on every backend
		// (audio_device.h), so it is not recorded as played.
		if (this->impl_->suspended)
		{
			return;
		}

		RecordedSound call;
		call.call = SoundCall::play_wave;
		call.bank = bank;
		call.wave = wave_index;
		call.volume = volume;
		call.pitch = pitch;
		call.pan = pan;
		this->impl_->record(call);
	}

	void AudioDevice::play_voice(VoiceHandle voice, bool loop, float volume,
		float pitch, float pan)
	{
		detail::VoiceRecord& state = this->impl_->voice(voice);

		// Shared voice play contract across sdl3/, webaudio/ and null/: a
		// paused voice resumes and keeps its loop, a playing one is left
		// alone, and only a stopped one starts with the loop it was asked for.
		// The call is recorded whichever branch it took, with the loop it
		// asked for.
		if (state.state == SoundState::paused)
		{
			state.state = SoundState::playing;
		}
		else if (state.state == SoundState::stopped)
		{
			state.state = SoundState::playing;
			state.looping = loop;
		}

		RecordedSound call;
		call.call = SoundCall::play_voice;
		call.bank = state.bank;
		call.wave = state.wave;
		call.voice = voice;
		call.loop = loop;
		call.volume = volume;
		call.pitch = pitch;
		call.pan = pan;
		this->impl_->record(call);
	}

	void AudioDevice::stop_voice(VoiceHandle voice, bool immediate)
	{
		detail::VoiceRecord& state = this->impl_->voice(voice);

		// The three stop branches follow the audio seam contract in order. An
		// immediate stop is the only one that stops immediately: asking a
		// looping voice to stop without it leaves the loop's current pass
		// playing and clears the loop flag, and asking a voice that is not
		// looping leaves the tail playing until its buffer drains - which is
		// the transition this backend has no clock for, and recording.h says
		// so rather than pretending otherwise.
		if (immediate)
		{
			state.state = SoundState::stopped;
		}
		else if (state.looping)
		{
			state.looping = false;
		}

		RecordedSound call;
		call.call = SoundCall::stop_voice;
		call.bank = state.bank;
		call.wave = state.wave;
		call.voice = voice;
		call.immediate = immediate;
		this->impl_->record(call);
	}

	void AudioDevice::pause_voice(VoiceHandle voice)
	{
		detail::VoiceRecord& state = this->impl_->voice(voice);
		if (state.state == SoundState::playing)
		{
			state.state = SoundState::paused;
		}

		RecordedSound call;
		call.call = SoundCall::pause_voice;
		call.bank = state.bank;
		call.wave = state.wave;
		call.voice = voice;
		this->impl_->record(call);
	}

	void AudioDevice::resume_voice(VoiceHandle voice)
	{
		detail::VoiceRecord& state = this->impl_->voice(voice);
		if (state.state == SoundState::paused)
		{
			state.state = SoundState::playing;
		}

		RecordedSound call;
		call.call = SoundCall::resume_voice;
		call.bank = state.bank;
		call.wave = state.wave;
		call.voice = voice;
		this->impl_->record(call);
	}

	void AudioDevice::set_voice_volume(VoiceHandle voice, float volume)
	{
		const detail::VoiceRecord& state = this->impl_->voice(voice);

		RecordedSound call;
		call.call = SoundCall::set_voice_volume;
		call.bank = state.bank;
		call.wave = state.wave;
		call.voice = voice;
		call.volume = volume;
		this->impl_->record(call);
	}

	void AudioDevice::set_voice_pitch(VoiceHandle voice, float pitch)
	{
		const detail::VoiceRecord& state = this->impl_->voice(voice);

		RecordedSound call;
		call.call = SoundCall::set_voice_pitch;
		call.bank = state.bank;
		call.wave = state.wave;
		call.voice = voice;
		call.pitch = pitch;
		this->impl_->record(call);
	}

	void AudioDevice::set_voice_pan(VoiceHandle voice, float pan)
	{
		const detail::VoiceRecord& state = this->impl_->voice(voice);

		RecordedSound call;
		call.call = SoundCall::set_voice_pan;
		call.bank = state.bank;
		call.wave = state.wave;
		call.voice = voice;
		call.pan = pan;
		this->impl_->record(call);
	}

	SoundState AudioDevice::voice_state(VoiceHandle voice) const
	{
		return this->impl_->voice(voice).state;
	}

	bool AudioDevice::is_voice_looping(VoiceHandle voice) const
	{
		return this->impl_->voice(voice).looping;
	}

	AudioDevice::StreamHandle AudioDevice::open_music_stream(
		const std::string& path)
	{
		// Validate the Ogg Vorbis file identically to raster/playback backends
		// so missing or corrupt files fail consistently under null audio.
		static_cast<void>(detail::OggVorbisStream::open_file(path));
		if (this->impl_->streams.size() >=
			static_cast<size_t>((std::numeric_limits<int>::max)()))
		{
			throw std::length_error(
				"Audio stream table exceeds the handle index range.");
		}
		const int index = static_cast<int>(this->impl_->streams.size());
		this->impl_->streams.push_back(Impl::StreamRecord{});
		return StreamHandle(index);
	}

	void AudioDevice::close_music_stream(StreamHandle stream)
	{
		const size_t index = detail::check_stream_handle(stream,
			this->impl_->streams.size());
		Impl::StreamRecord& record = this->impl_->streams[index];
		record.state = SoundState::stopped;
		record.looping = false;
		record.closed = true;
	}

	void AudioDevice::play_stream(StreamHandle stream, bool loop,
		float volume)
	{
		Impl::StreamRecord& state = this->impl_->stream(stream);
		if (state.state == SoundState::paused)
		{
			state.state = SoundState::playing;
		}
		else if (state.state == SoundState::stopped)
		{
			state.state = SoundState::playing;
			state.looping = loop;
		}

		RecordedSound call;
		call.call = SoundCall::play_stream;
		call.stream = stream;
		call.loop = loop;
		call.volume = volume;
		this->impl_->record(call);
	}

	void AudioDevice::stop_stream(StreamHandle stream)
	{
		Impl::StreamRecord& state = this->impl_->stream(stream);
		state.state = SoundState::stopped;
		state.looping = false;

		RecordedSound call;
		call.call = SoundCall::stop_stream;
		call.stream = stream;
		this->impl_->record(call);
	}

	void AudioDevice::pause_stream(StreamHandle stream)
	{
		Impl::StreamRecord& state = this->impl_->stream(stream);
		if (state.state == SoundState::playing)
		{
			state.state = SoundState::paused;
		}

		RecordedSound call;
		call.call = SoundCall::pause_stream;
		call.stream = stream;
		this->impl_->record(call);
	}

	void AudioDevice::resume_stream(StreamHandle stream)
	{
		Impl::StreamRecord& state = this->impl_->stream(stream);
		if (state.state == SoundState::paused)
		{
			state.state = SoundState::playing;
		}

		RecordedSound call;
		call.call = SoundCall::resume_stream;
		call.stream = stream;
		this->impl_->record(call);
	}

	void AudioDevice::set_stream_volume(StreamHandle stream, float volume)
	{
		static_cast<void>(this->impl_->stream(stream));

		RecordedSound call;
		call.call = SoundCall::set_stream_volume;
		call.stream = stream;
		call.volume = volume;
		this->impl_->record(call);
	}

	SoundState AudioDevice::stream_state(StreamHandle stream) const
	{
		return this->impl_->stream(stream).state;
	}

	bool AudioDevice::is_stream_looping(StreamHandle stream) const
	{
		return this->impl_->stream(stream).looping;
	}

	void AudioDevice::update()
	{

	}

	void AudioDevice::suspend()
	{
		this->impl_->suspended = true;
	}

	void AudioDevice::resume()
	{
		this->impl_->suspended = false;
	}

	bool AudioDevice::unlocked() const
	{
		return true;
	}

	// --- recording.h ---------------------------------------------------------

	const std::vector<RecordedSound>& recorded_sounds(const AudioDevice& device)
	{
		return device.impl()->recording;
	}

	void clear_recorded_audio(AudioDevice& device)
	{
		device.impl()->recording.clear();
	}

	const std::vector<std::string>& recorded_wave_names(
		const AudioDevice& device, AudioDevice::WaveBankHandle bank)
	{
		return device.impl()->tables.bank(bank);
	}

	const WaveBankData* recorded_memory_bank(
		const AudioDevice& device, AudioDevice::WaveBankHandle bank)
	{
		// Keep the same checked-handle behaviour as recorded_wave_names.
		std::ignore = device.impl()->tables.bank(bank);
		return device.impl()->memory_banks[static_cast<size_t>(bank.index())].get();
	}
}
