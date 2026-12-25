#pragma once

#include "engine/audio/audio_device.h"

#include <string>
#include <vector>

// The null backend's audio calls, for headless tests.
//
// Tests built with null audio may include this header.
// cmake/check_engine_includes.cmake scans engine/ and forbids includes from
// outside engine/audio/null/; this recording interface grants no exception to
// engine code. Its fields name no platform audio API.
//
// Records expose call order, bank and wave identity, voice handles and levels
// passed through the seam. SoundBank's level clamping, and that a refused NaN
// level records nothing, can be checked here;
// SoundBank::silent() declines playback instead of recording it. Between
// suspend() and resume(), play_wave is dropped and not recorded, as every
// backend drops it; voice calls are recorded as at any other time.
//
// There is no mixer or clock, so this backend cannot establish audible output,
// overlap, relative loudness or natural completion. voice_state() follows calls:
// a non-looping voice does not finish by itself, and stop_voice(false) does not
// stop its tail. A looping voice's non-immediate stop clears its loop flag;
// an immediate stop changes the state to stopped. This models explicit state
// transitions without the asynchronous buffer completion SDL3 and Web Audio
// report.
//
// open_wave_bank stores the supplied wave names without opening a container.
// Its missing-container failures cannot be exercised through this backend.
// WAV assets and Ogg Vorbis music streams (open_music_stream) read and
// validate their files on every backend, so their missing/corrupt file
// failures and optional-file fallback are observable under null too. Music
// streams do not advance or report natural EOF under null.
// File-backed loop regions stay in the unread container. play_voice records
// the loop it was asked for; recorded_memory_bank additionally exposes owned
// PCM samples and frame-based regions for the in-memory route. Neither record
// is a mixer. tests/audio/webaudio/webaudio_tests.cpp follows a region into the
// browser's source node.

namespace labrador
{
	// Which of the seam's verbs was called. One enumerator per method that
	// changes something; wave_index, voice_state, is_voice_looping,
	// stream_state and is_stream_looping are questions and are not recorded,
	// because their answers are the assertion.
	enum class SoundCall
	{
		play_wave,
		play_voice,
		stop_voice,
		pause_voice,
		resume_voice,
		set_voice_volume,
		set_voice_pitch,
		set_voice_pan,
		play_stream,
		stop_stream,
		pause_stream,
		resume_stream,
		set_stream_volume
	};

	// One call, exactly as the seam received it.
	//
	// Wave and voice calls fill bank and wave; voice calls also fill voice.
	// play_wave and play_voice fill the three levels, and play_voice also
	// fills loop. Voice level setters fill the level they set, and
	// stop_voice fills immediate. Stream calls fill stream (leaving bank and
	// wave at their defaults); play_stream fills loop and volume, and
	// set_stream_volume fills volume. Fields unused by the call retain the
	// defaults below.
	struct RecordedSound
	{
		SoundCall call = SoundCall::play_wave;

		AudioDevice::WaveBankHandle bank;
		int wave = -1;

		AudioDevice::VoiceHandle voice;
		AudioDevice::StreamHandle stream;
		bool loop = false;
		bool immediate = false;

		float volume = 0.0f;
		float pitch = 0.0f;
		float pan = 0.0f;
	};

	// Everything asked of `device` since it was constructed or last cleared,
	// in call order.
	//
	// The device owns the vector; adding a call or calling
	// clear_recorded_audio() may invalidate references to its entries.
	const std::vector<RecordedSound>& recorded_sounds(const AudioDevice& device);

	// Clears recorded audio calls without closing banks, voices, or streams.
	void clear_recorded_audio(AudioDevice& device);

	// The supplied wave names, in definition order; these indices are the
	// answers wave_index returns. The bank handle must resolve on this device.
	// The device owns the vector; opening another bank may invalidate this
	// reference. Copy names needed across that operation or device destruction.
	const std::vector<std::string>& recorded_wave_names(
		const AudioDevice& device, AudioDevice::WaveBankHandle bank);

	// The device's owned PCM input, or nullptr for a name-only file bank.
	// Checked handles follow recorded_wave_names. Borrowed until the owning
	// device implementation is destroyed; opening another bank retains it.
	const WaveBankData* recorded_memory_bank(
		const AudioDevice& device, AudioDevice::WaveBankHandle bank);
}
