#pragma once

#include "engine/audio/wave_data.h"
#include "engine/core/handle.h"

#include <memory>
#include <string>
#include <vector>

namespace labrador
{
	// What a voice is doing, in this engine's words rather than a library's.
	//
	// It is three values because that is what the thing has: a voice is
	// stopped, playing, or paused, and every audio API this engine is likely
	// to sit on spells those three. It is the engine's own enum rather than an
	// audio library's so that a game asking what its music is doing does not
	// have to name a platform to ask.
	enum class SoundState
	{
		stopped,
		playing,
		paused
	};

	// The audio backend seam.
	//
	// A concrete class with one implementation chosen at build time, for the
	// reasons engine/render/SEAM.md#2 gives for the renderer and
	// gamepad_reader.h repeats in two sentences: asking for a backend that was
	// not built is a missing symbol rather than a run-time answer (T5), a
	// vtable is a tax nothing has asked to pay (T8), and promoting a concrete
	// class to an interface later is mechanical and changes no call site. The
	// SDL3 implementation is engine/audio/sdl3/, the browser's Web Audio one
	// is engine/audio/webaudio/, the headless one is engine/audio/null/, and
	// nothing outside those folders names an audio API.
	//
	// IT IS WHAT MAKES THE MODULE TABLE TRUE. ARCHITECTURE has `audio`
	// depending on core and math, with SDL3 inside sdl3/ only, so the
	// engine's own vocabulary is spelt in its own types - a bank is a
	// WaveBankHandle, a persistent voice a VoiceHandle, and what a voice is
	// doing the SoundState above - and no header outside a backend folder
	// includes an audio library to say any of it.
	//
	// IT SHIPS WITH A HEADLESS IMPLEMENTATION, because PHILOSOPHY (Tests and
	// toolchain) requires that "a seam ships with its headless implementation,
	// or it has not shipped", since "a seam with only the platform's own
	// implementation behind it still requires the platform in order to
	// construct anything". SoundBank::silent() does not satisfy that rule and
	// must not be mistaken for something that does: it is a bank with no
	// content, which is a question about content and not about the platform.
	// engine/audio/null/ is the headless implementation, and
	// engine/audio/null/recording.h says what it makes assertable.
	//
	// WHERE THE CUT IS, AND WHAT IS DELIBERATELY ABOVE IT. Everything this
	// engine decides is above: which name means which wave, which handles are
	// valid, and the clamp that folds a volume into [0,1] and a pitch and a pan
	// into [-1,1] and refuses a NaN. Levels arrive here already clamped, never
	// NaN, and handles arrive here already checked. Below is what an audio API
	// actually does - open a container, find a name in it, build a voice, and
	// start, stop, adjust or report one - and nothing else.
	//
	// THE FILE ROUTE DELEGATES ITS CONTAINER TO THE BACKEND.
	// open_wave_bank takes a directory and a bank name, never a file name: the
	// extension, the reader and the bytes are the backend's business, exactly
	// as a swapchain is render/'s. What crosses instead is the list of wave
	// NAMES the definition beside the container says it holds, because that
	// list is content this engine parses out of its own JSON. A backend with
	// no container answers from that list; a backend with one checks the list
	// against it and throws naming the wave that is missing. The format itself
	// is written down once, in engine/audio/xwb_file.h, for a backend whose
	// audio API has no reader of its own. A backend whose API has one may keep
	// it, and that is why that cut sits above the format rather than at it.
	// open_memory_bank instead takes already decoded, owned PCM data, for WAV
	// assets and generated sounds. Each backend supplies its own playback
	// storage while preserving the shared samples and frame-based loop region.
	class AudioDevice
	{
	public:
		// A wave bank the device has open. The tag is never defined, like
		// SoundBank::Wave: it exists so a handle to a bank cannot be passed
		// where a handle to a voice belongs (core/handle.h).
		struct WaveBankResource;
		using WaveBankHandle = Handle<WaveBankResource>;

		// A voice: one persistent playing instance of one wave, which is what
		// sound_bank.h means by an effect instance. A one-shot has no handle,
		// because it has nothing anybody can do to it afterwards.
		struct Voice;
		using VoiceHandle = Handle<Voice>;

		// A streamed Ogg Vorbis music track, decoded incrementally as update()
		// runs rather than decoded into RAM at load time.
		struct Stream;
		using StreamHandle = Handle<Stream>;

		AudioDevice();
		~AudioDevice();

		AudioDevice(AudioDevice&&) noexcept;
		AudioDevice& operator=(AudioDevice&&) noexcept;

		// Load-time. Opens the wave bank named `name` under `directory`, and
		// takes `wave_names` as what the definition beside it says is in there.
		//
		// Throws std::runtime_error naming the file it looked for if the
		// container is not there or cannot be read - which is the throw a
		// caller catches to substitute SoundBank::silent() for an optional
		// bank, and the reason it is a runtime_error and not a logic_error.
		// A container this backend can read and not play is the same throw,
		// naming the wave: an encoding the backend's reader refuses, or, in a
		// browser, a sample rate that browser's Web Audio will not hold - the
		// standard promises only 8000 to 96000 Hz, and each browser takes its
		// own wider range. Running out of memory is not a missing container
		// and propagates as std::bad_alloc.
		//
		// Throws std::out_of_range naming the wave if the container is there
		// and does not hold a name `wave_names` lists. That is a content bug
		// rather than a missing file, it is not the same failure, and the two
		// are told apart by their type rather than by a flag.
		WaveBankHandle open_wave_bank(const std::string& directory,
			const std::string& name,
			const std::vector<std::string>& wave_names);

		// Load-time owned PCM input, checked before
		// publication. A malformed bank throws std::invalid_argument naming
		// the bank/wave; backend refusal throws a named std::runtime_error.
		// C++ allocation failure propagates as std::bad_alloc. A browser's
		// AudioBuffer refusal retains its original reason in runtime_error.
		// Banks and wave names are nonempty/NUL-free; waves have unique names,
		// nonempty whole mono/stereo frames at 8000..96000 Hz, frame counts
		// fitting int, at most 2 GiB of decoded PCM per wave and any nonempty
		// loop wholly in its wave.
		//
		// Passing an lvalue copies its data; std::move transfers it. After this
		// call returns, caller containers may be destroyed or reused: playback
		// borrows none of their storage. Banks and voices belong to the device
		// implementation; destroying or replacing it invalidates their handles.
		// Moving transfers that implementation, but does not redirect a
		// SoundBank's borrowed pointer to its original AudioDevice object.
		//
		// Final sample payload is 2 bytes per sample on null/SDL3 and 4 on
		// Web Audio, plus backend overhead. Web Audio conversion also holds
		// the input's 2-byte samples temporarily; an lvalue retains its
		// additional caller copy. Null also retains unused vector capacity.
		// No streaming or compressed input is implied.
		//
		// Loop fields are frames. Non-looping voices play the complete wave;
		// looping voices play from the start, then repeat the stored region.
		// Zero loop length means the whole wave, ignoring loop_start.
		WaveBankHandle open_memory_bank(WaveBankData data);

		// The index of `wave_name` within `bank`, or -1 if the bank has no such
		// wave. The index is the backend's own and means nothing to any other
		// bank, which is why SoundBank hands it back inside a WaveHandle.
		int wave_index(WaveBankHandle bank, const std::string& wave_name) const;

		// The number of waves in `bank`. Throws std::out_of_range for an
		// unresolved or unknown bank handle.
		int wave_count(WaveBankHandle bank) const;

		// Stops and destroys all one-shots and persistent voices referencing
		// `bank`, releases its decoded PCM/AudioBuffer storage, and marks the
		// handle closed. Idempotent on an already-closed valid handle; throws
		// std::out_of_range for an unresolved or out-of-range handle.
		// Subsequent wave_index, wave_count, create_voice, and play_wave calls
		// on a closed bank throw std::out_of_range.
		void close_wave_bank(WaveBankHandle bank) const;

		// Load-time. A voice that plays wave `wave_index` from `bank`, for a
		// caller that wants to stop, loop or adjust it later.
		VoiceHandle create_voice(WaveBankHandle bank, int wave_index);

		// Stops playback and marks `voice` destroyed. Idempotent on an
		// already-destroyed valid handle; throws std::out_of_range for an
		// unresolved or out-of-range handle. Subsequent voice verbs on a
		// destroyed handle throw std::out_of_range.
		void destroy_voice(VoiceHandle voice) const;

		// Fire-and-forget: a new voice each time, with nothing to hold
		// afterwards. Levels arrive clamped. Throws std::out_of_range if
		// `wave_index` is not a wave of `bank`, on every backend. Between
		// suspend() and resume() the one-shot is dropped and never replayed.
		void play_wave(WaveBankHandle bank, int wave_index, float volume,
			float pitch, float pan) const;

		// The persistent voice's verbs, one apiece. Levels arrive clamped and
		// handles arrive checked, so a backend implements each of these as the
		// single call its API spells it with and nothing else.
		void play_voice(VoiceHandle voice, bool loop, float volume, float pitch,
			float pan) const;
		void stop_voice(VoiceHandle voice, bool immediate) const;
		void pause_voice(VoiceHandle voice) const;
		void resume_voice(VoiceHandle voice) const;
		void set_voice_volume(VoiceHandle voice, float volume) const;
		void set_voice_pitch(VoiceHandle voice, float pitch) const;
		void set_voice_pan(VoiceHandle voice, float pan) const;
		SoundState voice_state(VoiceHandle voice) const;
		bool is_voice_looping(VoiceHandle voice) const;

		// Load-time. Opens an Ogg Vorbis file at UTF-8 `path` for incremental
		// streaming. Throws std::invalid_argument if `path` contains an
		// embedded NUL, std::out_of_range naming `path` if the file does not
		// exist, std::bad_alloc on allocation failure, and std::runtime_error
		// naming `path` if it cannot be opened, decoded, or has unsupported
		// channel count / sample rate.
		StreamHandle open_music_stream(const std::string& path);

		// Stops playback, closes the underlying decoder/file handle, and
		// releases the slot's buffers. Idempotent on an already-closed valid
		// handle; throws std::out_of_range for an out-of-range or default
		// handle. Playback and query verbs on a closed handle throw
		// std::out_of_range.
		void close_music_stream(StreamHandle stream) const;

		// Stream playback verbs. Levels arrive clamped in [0, 1]. Throws
		// std::out_of_range for an invalid handle.
		//
		// play_stream starts from the beginning when stopped, resumes when
		// paused, and updates volume when already playing. stop_stream stops
		// immediately and rewinds to the start. AudioDevice::update() refills
		// active streams each frame on desktop and browser backends.
		void play_stream(StreamHandle stream, bool loop, float volume) const;
		void stop_stream(StreamHandle stream) const;
		void pause_stream(StreamHandle stream) const;
		void resume_stream(StreamHandle stream) const;
		void set_stream_volume(StreamHandle stream, float volume) const;
		SoundState stream_state(StreamHandle stream) const;
		bool is_stream_looping(StreamHandle stream) const;

		// The shell's three, and the whole of what app/ knows about audio.
		//
		// update() processes audio once a frame, after the states have updated.
		// SDL3 retries an unavailable default output once a second while
		// active, with an immediate attempt on the next update after resume().
		// Recovery drops one-shots and stops persistent voices and active
		// music streams; their handles remain valid, and the game may play
		// them again. Other reset failures propagate as exceptions. No output
		// is recreated while suspended.
		void update();

		// The window was minimised, the system power-suspended or the page
		// hidden, and then came back. Losing the foreground alone suspends
		// nothing: a game behind another window keeps its sound. What
		// suspension costs the platform is the platform's affair.
		//
		// A one-shot asked for while suspended is dropped on every backend,
		// for the reason the gesture paragraph below gives: a sound effect
		// that plays late plays wrong, and the game's updates go on while it
		// is minimised. Persistent voices and music streams keep their states
		// and calls; what is playing is heard again after resume(), from where
		// it stopped.
		void suspend();
		void resume();

		// Whether the backend's audio output is currently unlocked for immediate
		// playback. Returns true on null and SDL3; on Web Audio returns true
		// only when an AudioContext exists and its state is "running".
		bool unlocked() const;

		// SOME PLATFORMS WITHHOLD SOUND UNTIL THE PLAYER HAS DONE SOMETHING. A
		// browser lets a page play nothing before its first key press, click
		// or touch, and the Web Audio backend waits for that event itself, so
		// nothing is asked of a caller. What a caller sees before then: a
		// one-shot from play_wave is dropped, because a sound effect that plays
		// late plays wrong; a voice or music stream asked to play answers
		// playing and starts from where it was when sound is allowed, which is
		// what music started at boot wants. Every other call behaves as it
		// always does. A platform
		// with no audio output at all answers the same way for ever.
		//
		// A GAMEPAD BUTTON IS NOT THAT EVENT. The backend hears keys, mouse
		// buttons, pointers and touches. A pad is polled, and a browser has no
		// event for its buttons, so nothing tells the backend one was pressed.
		// Expect a player who uses only a pad to hear nothing until the page
		// has had one key press, click or touch; a game meant to be played
		// that way asks for one on its page before it starts. A browser that
		// counts a pad press as activity on the page changes this only for a
		// bank opened after the press, which is not something to rely on. This
		// device does not read pads to find out: input is not audio's to
		// depend on.

		// The backend's own state, for a backend header that has to reach it.
		// Declared here and defined in engine/audio/<backend>/, so naming it is
		// a deliberate include of a backend folder rather than something a game
		// file can do by accident - engine/render/renderer.h carries the same
		// pair for the same reason. The one thing in this tree that uses it is
		// engine/audio/null/recording.h, which is how a test reads back what
		// was played, and the include wall is what keeps that the only one.
		struct Impl;
		Impl* impl() const { return this->impl_.get(); }

	private:
		std::unique_ptr<Impl> impl_;
	};
}
