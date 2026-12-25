#include "engine/audio/audio_device.h"
#include "engine/audio/ogg_vorbis_stream.h"
#include "engine/audio/wave_data_checks.h"
#include "engine/audio/webaudio/wave_limits.h"
#include "engine/audio/wave_data.h"
#include "engine/audio/wave_tables.h"

#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

// The Web Audio backend behind the seam; audio_library.js and
// audio_stream_library.js in engine/audio/webaudio/ own the browser's
// AudioContext runtime.
//
// WHAT THIS FILE OWNS THAT THE SEAM DOES NOT. Five things, the first of them
// shared with sdl3/ and the rest the browser's:
//
//  - THE CONTENT. The container route reads .xwb through the engine's reader
//    (engine/audio/xwb_file.h); the memory route takes owned decoded samples.
//    Every wave arrives as 16-bit PCM and becomes an AudioBuffer of floats at load,
//    so nothing is decoded while a sound plays and the samples the engine read
//    are dropped once the browser holds them. A wave at a rate the browser's
//    AudioBuffer refuses fails the load with a runtime_error naming it.
//  - THE NODE GRAPH. A voice is an AudioBufferSourceNode through a GainNode
//    and a StereoPannerNode, the three levels the seam hands over. Pitch is
//    an octave either way at the ends of [-1,1], so the rate is two to the
//    power of the pitch.
//  - PAUSE, WHICH WEB AUDIO DOES NOT HAVE. A source node plays once and is
//    thrown away. A pause here records where the voice had got to, by the
//    context's clock and the rate it was playing at, and a resume starts a new
//    node from there; a pitch change while playing rebases that arithmetic so
//    the position stays true. This backend tracks that offset explicitly
//    because Web Audio does not expose a mutable playback cursor.
//  - THE GESTURE. A browser lets a page make sound only after the person has
//    pressed, clicked or touched something (the autoplay policy). This backend
//    creates its AudioContext inside the first such event, or when its first
//    bank opens if the page has had one already, and before then there is
//    nothing to play through. A device that opens neither a bank nor a music
//    stream never makes a context, so a game with no sound costs the page
//    none. audio_device.h
//    states what the wait means for a caller, because it is a contract rather
//    than a detail: a one-shot asked for before then is dropped, and a
//    persistent voice asked to play starts when sound is allowed and answers
//    playing meanwhile. Not every key is a gesture: Escape is not, by the
//    HTML standard's list, and a context made inside its keydown is refused
//    with a console warning and left suspended. So the listener asks
//    navigator.userActivation whether the page is active at that moment, and
//    where a browser cannot say, leaves Escape out by name.
//  - NO AUDIO AT ALL, which is a page without Web Audio and is also Node, where
//    this configuration's tests run. The device then has no context and never
//    will; banks are still read and checked, every handle and every state
//    transition still behaves, and nothing sounds. It matches how SDL3
//    behaves on a machine with no audio endpoint, and the reason the tests
//    under
//    Node exercise this file rather than skip it.
//
// THE LISTENER IS THE BACKEND'S, ON THE WINDOW, NOT THE ENGINE WINDOW'S,
// because the alternative crosses a wall for nothing. The engine's web window
// (engine/app/web/window.cpp) already hears every key and click, but for it to
// unlock audio it would have to reach an AudioDevice - app/ may lean on
// audio/, so that is legal - and the seam would grow a verb ("the person did
// something") that two of its three backends would implement as nothing. The
// autoplay policy is a property of this platform's audio API, so its answer
// lives beside that API, in capture-phase listeners on `window` that hear the
// event whatever element it is for, which also means a click on the page
// around the canvas counts. They are registered while a device exists and
// removed when it dies.
//
// NATURAL COMPLETION AND NON-IMMEDIATE STOP. A voice told to stop without
// `immediate` that is not looping plays out to the end of its wave and then
// answers stopped. The null backend has no clock, so it keeps answering
// playing (engine/audio/null/recording.h); both SDL3's software mixer and
// this backend report the natural end from the next voice_state().

// Runtime implemented in engine/audio/webaudio/audio_library.js and
// engine/audio/webaudio/audio_stream_library.js, linked via --js-library in
// engine/CMakeLists.txt.
extern "C"
{
	void labrador_audio_install();
	void labrador_audio_stream_install();
	int labrador_audio_open();
	void labrador_audio_close(int device);
	int labrador_audio_add_bank(int device);
	int labrador_audio_add_wave(int device, int bank, int channels, int rate,
		int frames, const short* samples, int loop_start, int loop_length);
	int labrador_audio_bank_error_length(int device);
	void labrador_audio_bank_error_copy(int device, char* output, int bytes);
	void labrador_audio_play_wave(int device, int bank, int wave,
		double volume, double rate, double pan);
	int labrador_audio_create_voice(int device, int bank, int wave);
	void labrador_audio_voice_play(int device, int voice, int loop);
	void labrador_audio_voice_stop(int device, int voice);
	void labrador_audio_voice_exit_loop(int device, int voice);
	void labrador_audio_voice_pause(int device, int voice);
	void labrador_audio_voice_resume(int device, int voice);
	void labrador_audio_voice_volume(int device, int voice, double volume);
	void labrador_audio_voice_rate(int device, int voice, double rate);
	void labrador_audio_voice_pan(int device, int voice, double pan);
	int labrador_audio_voice_ended(int device, int voice);
	void labrador_audio_suspend(int device);
	void labrador_audio_resume(int device);
	void labrador_audio_close_bank(int device, int bank);
	void labrador_audio_destroy_voice(int device, int voice);
	int labrador_audio_unlocked(int device);
	int labrador_audio_add_stream(int device, int sample_rate);
	void labrador_audio_stream_close(int device, int stream);
	void labrador_audio_stream_play(int device, int stream, double volume);
	void labrador_audio_stream_stop(int device, int stream);
	void labrador_audio_stream_pause(int device, int stream);
	void labrador_audio_stream_resume(int device, int stream);
	void labrador_audio_stream_volume(int device, int stream, double volume);
	int labrador_audio_stream_needs_frames(int device, int stream);
	int labrador_audio_stream_push(int device, int stream, const float* left,
		const float* right, int frames, int is_eof);
	int labrador_audio_stream_finished(int device, int stream);
}
namespace labrador
{
	namespace
	{
		// Pitch mapping shared across audio backends: 2^pitch (one octave per
		// unit across [-1, 1]).
		double playback_rate(float pitch)
		{
			return std::exp2(static_cast<double>(pitch));
		}
	}

	struct AudioDevice::Impl
	{
		Impl()
		{
			labrador_audio_install();
			labrador_audio_stream_install();
			this->device = labrador_audio_open();
		}

		~Impl()
		{
			labrador_audio_close(this->device);
		}

		Impl(const Impl&) = delete;
		Impl& operator=(const Impl&) = delete;

		// This device's index in Module.labradorAudio's table.
		int device = -1;

		// Each bank's wave names, in its data order, which is the index
		// wave_index answers with and the JavaScript side's index too. The
		// JavaScript side holds each voice's nodes and position; these tables
		// hold its three-valued state and loop flag (VoiceRecord), so that
		// what a game is told does not depend on a promise settling.
		detail::WaveTables tables;

		struct WebStream
		{
			detail::OggVorbisStream decoder;
			SoundState state = SoundState::stopped;
			bool looping = false;
			bool closed = false;
		};

		static constexpr int stream_chunk_frames = 4096;
		std::vector<WebStream> streams;
		std::vector<float> stream_interleaved;
		std::vector<float> stream_left;
		std::vector<float> stream_right;

		WebStream& stream(StreamHandle handle)
		{
			const size_t index = detail::check_stream_handle(handle,
				this->streams.size());
			WebStream& entry = this->streams[index];
			if (entry.closed)
			{
				throw std::out_of_range(
					"AudioDevice stream handle has been closed.");
			}
			return entry;
		}

		WebStream& settled_stream(StreamHandle handle)
		{
			WebStream& entry = this->stream(handle);
			if (entry.state == SoundState::playing &&
				labrador_audio_stream_finished(this->device, handle.index()) != 0)
			{
				entry.state = SoundState::stopped;
				entry.looping = false;
			}
			return entry;
		}

		void pump_stream(int index)
		{
			WebStream& entry = this->streams[static_cast<size_t>(index)];
			if (entry.closed || entry.state != SoundState::playing)
			{
				return;
			}
			if (labrador_audio_stream_finished(this->device, index) != 0)
			{
				entry.state = SoundState::stopped;
				entry.looping = false;
				return;
			}
			if (labrador_audio_stream_needs_frames(this->device, index) == 0)
			{
				return;
			}

			const size_t mono_samples = static_cast<size_t>(stream_chunk_frames);
			const size_t stereo_samples = mono_samples * 2u;
			if (this->stream_interleaved.size() < stereo_samples ||
				this->stream_left.size() < mono_samples ||
				this->stream_right.size() < mono_samples)
			{
				std::vector<float> interleaved(stereo_samples, 0.0f);
				std::vector<float> left(mono_samples, 0.0f);
				std::vector<float> right(mono_samples, 0.0f);
				this->stream_interleaved = std::move(interleaved);
				this->stream_left = std::move(left);
				this->stream_right = std::move(right);
			}

			while (labrador_audio_stream_needs_frames(this->device, index) != 0)
			{
				const int got = entry.decoder.read_looping_stereo_float(
					this->stream_interleaved.data(), stream_chunk_frames,
					entry.looping);
				const bool reached_eof = (got == 0);
				for (int i = 0; i < got; ++i)
				{
					this->stream_left[static_cast<size_t>(i)] =
						this->stream_interleaved[static_cast<size_t>(i) * 2u];
					this->stream_right[static_cast<size_t>(i)] =
						this->stream_interleaved[static_cast<size_t>(i) * 2u + 1u];
				}
				const int pushed = labrador_audio_stream_push(this->device,
					index, this->stream_left.data(), this->stream_right.data(),
					got, reached_eof ? 1 : 0);
				if (reached_eof)
				{
					if (labrador_audio_stream_finished(this->device, index) != 0)
					{
						entry.state = SoundState::stopped;
						entry.looping = false;
					}
					break;
				}
				if (pushed == 0)
				{
					break;
				}
			}
		}

		std::string bank_failure() const
		{
			const int length = labrador_audio_bank_error_length(this->device);
			std::string message(static_cast<size_t>(length), '\0');
			labrador_audio_bank_error_copy(this->device, message.data(), length + 1);
			return message;
		}

		WaveBankHandle publish_bank(const WaveBankData& data,
			std::vector<std::string> names, const std::string& label)
		{
			for (const WaveData& wave : data.waves)
			{
				detail::check_web_audio_wave_counts(wave.frames(), wave.loop_start,
					wave.loop_length, label, wave.name);
			}
			// Complete every C++ allocation before the JavaScript side changes.
			// Moving this names vector into the reserved slot cannot allocate.
			this->tables.reserve_bank();
			const int bank = labrador_audio_add_bank(this->device);
			if (bank < 0)
			{
				throw std::runtime_error("Failed to open wave bank '" + label +
					"': " + this->bank_failure());
			}
			for (const WaveData& wave : data.waves)
			{
				if (labrador_audio_add_wave(this->device, bank,
					wave.channels, wave.sample_rate,
					static_cast<int>(wave.frames()), wave.samples.data(),
					wave.loop_length == 0 ? 0 : static_cast<int>(wave.loop_start),
					static_cast<int>(wave.loop_length)) == 0)
				{
					throw std::runtime_error("Failed to open wave bank '" + label +
						"' wave '" + wave.name + "': " + this->bank_failure());
				}
			}
			return this->tables.add_bank(std::move(names));
		}

		detail::VoiceRecord& voice(VoiceHandle handle)
		{
			return this->tables.voice(handle);
		}

		// Auto-stop: a playing voice whose wave has run out answers stopped
		// from the next question anybody asks about it.
		detail::VoiceRecord& settled(VoiceHandle handle)
		{
			detail::VoiceRecord& state = this->voice(handle);
			if (state.state == SoundState::playing &&
				labrador_audio_voice_ended(this->device, handle.index()) != 0)
			{
				state.state = SoundState::stopped;
			}
			return state;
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
		const std::string path = detail::container_path(directory, name);
		WaveBankData data = detail::open_validated_xwb(path, wave_names);

		std::vector<std::string> names;
		names.reserve(data.waves.size());
		for (const WaveData& wave : data.waves)
		{
			names.push_back(wave.name);
		}

		return this->impl_->publish_bank(data, std::move(names), path);
	}

	AudioDevice::WaveBankHandle AudioDevice::open_memory_bank(WaveBankData data)
	{
		detail::validate_wave_bank_data(data);
		std::vector<std::string> names;
		names.reserve(data.waves.size());
		for (const WaveData& wave : data.waves)
		{
			names.push_back(wave.name);
		}
		// add_wave copies every sample into owned AudioBuffer channel storage.
		// Neither this temporary bank nor its caller's memory is borrowed.
		return this->impl_->publish_bank(data, std::move(names), data.name);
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
		if (this->impl_->tables.close_bank(bank))
		{
			labrador_audio_close_bank(this->impl_->device, bank.index());
		}
	}

	AudioDevice::VoiceHandle AudioDevice::create_voice(WaveBankHandle bank,
		int wave_index)
	{
		this->impl_->tables.check_voice_wave(bank, wave_index);
		this->impl_->tables.reserve_voice();

		const int voice = labrador_audio_create_voice(this->impl_->device,
			bank.index(), wave_index);
		this->impl_->tables.add_voice(detail::VoiceRecord{ bank,
			wave_index, SoundState::stopped, false });
		return VoiceHandle(voice);
	}

	void AudioDevice::destroy_voice(VoiceHandle voice) const
	{
		if (this->impl_->tables.close_voice(voice))
		{
			labrador_audio_destroy_voice(this->impl_->device, voice.index());
		}
	}

	void AudioDevice::play_wave(WaveBankHandle bank, int wave_index,
		float volume, float pitch, float pan) const
	{
		this->impl_->tables.check_played_wave(bank, wave_index);

		labrador_audio_play_wave(this->impl_->device, bank.index(), wave_index,
			volume, playback_rate(pitch), pan);
	}

	void AudioDevice::play_voice(VoiceHandle voice, bool loop, float volume,
		float pitch, float pan) const
	{
		detail::VoiceRecord& state = this->impl_->settled(voice);
		const int device = this->impl_->device;

		// Apply the levels before starting playback.
		labrador_audio_voice_volume(device, voice.index(), volume);
		labrador_audio_voice_rate(device, voice.index(), playback_rate(pitch));
		labrador_audio_voice_pan(device, voice.index(), pan);

		// Audio seam play contract: a paused voice resumes where it was and
		// keeps its loop, a playing one is left alone, and only a stopped one
		// starts
		// from the beginning with the loop it was asked for.
		if (state.state == SoundState::paused)
		{
			labrador_audio_voice_resume(device, voice.index());
			state.state = SoundState::playing;
		}
		else if (state.state == SoundState::stopped)
		{
			labrador_audio_voice_play(device, voice.index(), loop ? 1 : 0);
			state.state = SoundState::playing;
			state.looping = loop;
		}
	}

	void AudioDevice::stop_voice(VoiceHandle voice, bool immediate) const
	{
		detail::VoiceRecord& state = this->impl_->settled(voice);

		// Audio seam stop branches in order (see the natural-completion note
		// at the top of this file).
		if (immediate)
		{
			labrador_audio_voice_stop(this->impl_->device, voice.index());
			state.state = SoundState::stopped;
		}
		else if (state.looping)
		{
			labrador_audio_voice_exit_loop(this->impl_->device, voice.index());
			state.looping = false;
		}
	}

	void AudioDevice::pause_voice(VoiceHandle voice) const
	{
		detail::VoiceRecord& state = this->impl_->settled(voice);
		if (state.state == SoundState::playing)
		{
			labrador_audio_voice_pause(this->impl_->device, voice.index());
			state.state = SoundState::paused;
		}
	}

	void AudioDevice::resume_voice(VoiceHandle voice) const
	{
		detail::VoiceRecord& state = this->impl_->settled(voice);
		if (state.state == SoundState::paused)
		{
			labrador_audio_voice_resume(this->impl_->device, voice.index());
			state.state = SoundState::playing;
		}
	}

	void AudioDevice::set_voice_volume(VoiceHandle voice, float volume) const
	{
		std::ignore = this->impl_->voice(voice);
		labrador_audio_voice_volume(this->impl_->device, voice.index(), volume);
	}

	void AudioDevice::set_voice_pitch(VoiceHandle voice, float pitch) const
	{
		std::ignore = this->impl_->voice(voice);
		labrador_audio_voice_rate(this->impl_->device, voice.index(),
			playback_rate(pitch));
	}

	void AudioDevice::set_voice_pan(VoiceHandle voice, float pan) const
	{
		std::ignore = this->impl_->voice(voice);
		labrador_audio_voice_pan(this->impl_->device, voice.index(), pan);
	}

	SoundState AudioDevice::voice_state(VoiceHandle voice) const
	{
		return this->impl_->settled(voice).state;
	}

	bool AudioDevice::is_voice_looping(VoiceHandle voice) const
	{
		return this->impl_->voice(voice).looping;
	}

	AudioDevice::StreamHandle AudioDevice::open_music_stream(
		const std::string& path)
	{
		detail::OggVorbisStream decoded =
			detail::OggVorbisStream::open_file(path);
		if (this->impl_->streams.size() >=
			static_cast<size_t>(std::numeric_limits<int>::max()))
		{
			throw std::length_error(
				"Audio stream table exceeds the handle index range.");
		}
		// Reserve C++ storage before mutating JS so bad_alloc never desyncs tables.
		this->impl_->streams.reserve(this->impl_->streams.size() + 1u);
		const int rate = decoded.sample_rate();
		const int index = labrador_audio_add_stream(this->impl_->device, rate);
		if (index < 0)
		{
			throw std::runtime_error("Failed to open music stream '" + path +
				"': " + this->impl_->bank_failure());
		}
		Impl::WebStream entry;
		entry.decoder = std::move(decoded);
		this->impl_->streams.push_back(std::move(entry));
		return StreamHandle(index);
	}

	void AudioDevice::close_music_stream(StreamHandle stream) const
	{
		const size_t index = detail::check_stream_handle(stream,
			this->impl_->streams.size());
		Impl::WebStream& entry = this->impl_->streams[index];
		if (entry.closed)
		{
			return;
		}
		entry.closed = true;
		entry.state = SoundState::stopped;
		entry.looping = false;
		entry.decoder = detail::OggVorbisStream();
		labrador_audio_stream_close(this->impl_->device, stream.index());
	}

	void AudioDevice::play_stream(StreamHandle stream, bool loop,
		float volume) const
	{
		Impl::WebStream& entry = this->impl_->settled_stream(stream);
		if (entry.state == SoundState::paused)
		{
			entry.state = SoundState::playing;
			labrador_audio_stream_volume(this->impl_->device, stream.index(),
				volume);
			labrador_audio_stream_resume(this->impl_->device, stream.index());
			this->impl_->pump_stream(stream.index());
		}
		else if (entry.state == SoundState::stopped)
		{
			if (!entry.decoder.rewind())
			{
				entry.state = SoundState::stopped;
				entry.looping = false;
				return;
			}
			entry.state = SoundState::playing;
			entry.looping = loop;
			labrador_audio_stream_play(this->impl_->device, stream.index(),
				volume);
			this->impl_->pump_stream(stream.index());
		}
		else
		{
			labrador_audio_stream_volume(this->impl_->device, stream.index(),
				volume);
		}
	}

	void AudioDevice::stop_stream(StreamHandle stream) const
	{
		Impl::WebStream& entry = this->impl_->settled_stream(stream);
		entry.state = SoundState::stopped;
		entry.looping = false;
		static_cast<void>(entry.decoder.rewind());
		labrador_audio_stream_stop(this->impl_->device, stream.index());
	}

	void AudioDevice::pause_stream(StreamHandle stream) const
	{
		Impl::WebStream& entry = this->impl_->settled_stream(stream);
		if (entry.state == SoundState::playing)
		{
			entry.state = SoundState::paused;
			labrador_audio_stream_pause(this->impl_->device, stream.index());
			if (labrador_audio_stream_finished(this->impl_->device,
					stream.index()) != 0)
			{
				entry.state = SoundState::stopped;
				entry.looping = false;
			}
		}
	}

	void AudioDevice::resume_stream(StreamHandle stream) const
	{
		Impl::WebStream& entry = this->impl_->settled_stream(stream);
		if (entry.state == SoundState::paused)
		{
			entry.state = SoundState::playing;
			labrador_audio_stream_resume(this->impl_->device, stream.index());
			this->impl_->pump_stream(stream.index());
		}
	}

	void AudioDevice::set_stream_volume(StreamHandle stream, float volume) const
	{
		std::ignore = this->impl_->stream(stream);
		labrador_audio_stream_volume(this->impl_->device, stream.index(),
			volume);
	}

	SoundState AudioDevice::stream_state(StreamHandle stream) const
	{
		return this->impl_->settled_stream(stream).state;
	}

	bool AudioDevice::is_stream_looping(StreamHandle stream) const
	{
		return this->impl_->stream(stream).looping;
	}

	void AudioDevice::update()
	{
		for (size_t i = 0; i < this->impl_->streams.size(); ++i)
		{
			this->impl_->pump_stream(static_cast<int>(i));
		}
	}

	void AudioDevice::suspend()
	{
		labrador_audio_suspend(this->impl_->device);
	}

	void AudioDevice::resume()
	{
		labrador_audio_resume(this->impl_->device);
	}

	bool AudioDevice::unlocked() const
	{
		return labrador_audio_unlocked(this->impl_->device) != 0;
	}
}
