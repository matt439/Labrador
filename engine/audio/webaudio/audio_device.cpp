#include "engine/audio/audio_device.h"
#include "engine/audio/ogg_vorbis_stream.h"
#include "engine/audio/wave_data_checks.h"
#include "engine/audio/webaudio/wave_limits.h"
#include "engine/audio/wave_data.h"
#include "engine/audio/wave_tables.h"
#include "engine/audio/xwb_file.h"

#include <emscripten/emscripten.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <exception>
#include <limits>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

// The Web Audio backend: the browser's AudioContext behind the seam, and the
// only file in this repository that names it.
//
// WHAT THIS FILE OWNS THAT THE SEAM DOES NOT. Five things, the first of them
// the one xaudio2/ also lists and the rest the browser's:
//
//  - THE CONTENT. The container route reads .xwb through the engine's reader
//    (engine/audio/xwb_file.h); the memory route takes owned decoded samples.
//    Every wave arrives as 16-bit PCM and becomes an AudioBuffer of floats at load,
//    so nothing is decoded while a sound plays and the samples the engine read
//    are dropped once the browser holds them. A wave at a rate the browser's
//    AudioBuffer refuses fails the load with a runtime_error naming it.
//  - THE NODE GRAPH. A voice is an AudioBufferSourceNode through a GainNode
//    and a StereoPannerNode, the three levels the seam hands over. Pitch is
//    DirectXTK's: an octave either way at the ends of [-1,1], so the rate is
//    two to the power of the pitch.
//  - PAUSE, WHICH WEB AUDIO DOES NOT HAVE. A source node plays once and is
//    thrown away. A pause here records where the voice had got to, by the
//    context's clock and the rate it was playing at, and a resume starts a new
//    node from there; a pitch change while playing rebases that arithmetic so
//    the position stays true. It is the one piece of bookkeeping XAudio2 does
//    for its caller and this API does not.
//  - THE GESTURE. A browser lets a page make sound only after the person has
//    pressed, clicked or touched something (the autoplay policy). This backend
//    creates its AudioContext inside the first such event, or when its first
//    bank opens if the page has had one already, and before then there is
//    nothing to play through. A device that never opens a bank never makes a
//    context, so a game with no sound costs the page none. audio_device.h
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
//    transition still behaves, and nothing sounds. It is the answer XAudio2
//    gives on a machine with no audio endpoint, and the reason the tests under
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
// WHAT IS NOT THE SAME AS XAUDIO2, said where it is decided. A voice told to
// stop without `immediate` that is not looping plays out to the end of its
// wave and then answers stopped. XAudio2, under DirectXTK, falls silent at
// once and goes on answering playing until it is stopped immediately, because
// the stop it asks for keeps the buffer queued; this backend gives the outcome
// the seam's words describe instead. The null backend has no clock, so it
// keeps answering playing as XAudio2 does (engine/audio/null/recording.h),
// and only this backend reports the natural end. A non-looping voice that
// reaches its end answers stopped from the next voice_state(), exactly as
// DirectXTK's GetState does.

// Global rather than in labrador::, because EM_JS declares a C function, and
// prefixed for the same reason.
//
// THE JAVASCRIPT IS ONE OBJECT, Module.labradorAudio, installed once and
// shared by every device the module creates; each function below is a single
// call into it. A device is an index into its table, a bank and a voice are
// indices into the device's, and those indices are the same ones the C++ side
// hands out, because both sides push in the same order.
EM_JS(void, labrador_audio_install, (), {
	if (Module.labradorAudio) {
		return;
	}

	const Context = (typeof AudioContext !== "undefined") ? AudioContext
		: (typeof webkitAudioContext !== "undefined") ? webkitAudioContext
		: undefined;
	const usable = Context !== undefined && typeof AudioBuffer !== "undefined";
	const gestures = ["keydown", "mousedown", "pointerdown", "pointerup",
		"touchend"];

	function grants_activation(event) {
		if (typeof navigator !== "undefined" && navigator.userActivation) {
			return navigator.userActivation.isActive;
		}
		return !(event.type === "keydown" && event.key === "Escape");
	}

	function position(device, voice) {
		if (!voice.source) {
			return voice.offset;
		}
		let at = voice.offset +
			(device.context.currentTime - voice.started_at) * voice.rate;
		const wave = device.banks[voice.bank][voice.wave];
		if (voice.loop && at >= wave.loop_end && wave.loop_end > wave.loop_start) {
			at = wave.loop_start +
				(at - wave.loop_start) % (wave.loop_end - wave.loop_start);
		}
		return at;
	}

	function detach(voice) {
		const source = voice.source;
		if (!source) {
			return;
		}
		voice.source = null;
		source.onended = null;
		try {
			source.stop();
		} catch (refused) {
			// A source whose start() never ran, and a second stop() in older
			// engines, answer InvalidStateError: there is nothing to stop.
			// Anything else is not that, and is not swallowed.
			if (refused.name !== "InvalidStateError") {
				throw refused;
			}
		}
		source.disconnect();
		voice.gain.disconnect();
		voice.panner.disconnect();
		voice.gain = null;
		voice.panner = null;
	}

	function connect(device, wave, volume, rate, pan, loop) {
		const context = device.context;
		const source = new AudioBufferSourceNode(context, {
			buffer: wave.buffer,
			playbackRate: rate,
			loop: loop,
			loopStart: wave.has_region ? wave.loop_start : 0,
			loopEnd: wave.has_region ? wave.loop_end : 0,
		});
		const gain = new GainNode(context, { gain: volume });
		const panner = new StereoPannerNode(context, { pan: pan });
		source.connect(gain);
		gain.connect(panner);
		panner.connect(context.destination);
		return { source: source, gain: gain, panner: panner };
	}

	function start(device, voice) {
		const wave = device.banks[voice.bank][voice.wave];
		if (!device.context || voice.source) {
			return;
		}
		if (!voice.loop && voice.offset >= wave.duration) {
			voice.offset = 0;
			voice.ended = true;
			voice.active = false;
			return;
		}
		const nodes = connect(device, wave, voice.volume, voice.rate, voice.pan,
			voice.loop);
		voice.source = nodes.source;
		voice.gain = nodes.gain;
		voice.panner = nodes.panner;
		voice.started_at = device.context.currentTime;
		const source = nodes.source;
		source.onended = () => {
			if (voice.source !== source) {
				return;
			}
			detach(voice);
			voice.offset = 0;
			voice.active = false;
			voice.ended = true;
		};
		source.start(0, voice.offset);
	}

	function suspend_context(device) {
		if (device.closing || device.suspend_pending || !device.context ||
			device.context.state === "suspended" || device.context.state === "closed") {
			return;
		}
		const context = device.context;
		device.suspend_pending = context.suspend().then(() => {
			device.suspend_pending = null;
			if (!device.closing && !device.suspended) {
				resume_context(device);
			}
		}, async (error) => {
			device.suspend_pending = null;
			if (device.closing && device.close_pending &&
				error?.name === "InvalidStateError") {
				try {
					await device.close_pending;
				} catch (close_error) {
					throw new AggregateError([error, close_error], "Web Audio suspend and close failed");
				}
				if (context.state === "closed") {
					return;
				}
			}
			throw error;
		});
	}

	function resume_context(device) {
		if (device.closing || device.resume_pending || device.context.state === "running") {
			return;
		}
		const context = device.context;
		// Keep the observed promise, not an optimistic running flag. A second
		// trusted gesture while the browser is resuming shares this request.
		device.resume_pending = context.resume().then(() => {
			device.resume_pending = null;
			if (!device.closing && device.suspended) {
				suspend_context(device);
			}
		}, async (error) => {
			device.resume_pending = null;
			// Firefox rejects an outstanding resume when our own teardown
			// closes it. Do not hide other InvalidStateErrors or device errors.
			if (device.closing && device.close_pending &&
				error?.name === "InvalidStateError" &&
				error.message === "Closed before resume completed") {
				// Firefox can reject resume before the graph-thread close has
				// changed state (Mozilla bug 2070740). Confirm our own close,
				// rather than treating a closing flag as completed teardown.
				try {
					await device.close_pending;
				} catch (close_error) {
					throw new AggregateError([error, close_error], "Web Audio resume and close failed");
				}
				if (context.state === "closed") {
					return;
				}
			}
			throw error;
		});
	}

	function detach_stream_sources(stream) {
		for (const item of stream.sources) {
			const source = item.source;
			source.onended = null;
			try {
				source.stop();
			} catch (refused) {
				if (refused.name !== "InvalidStateError") {
					throw refused;
				}
			}
			source.disconnect();
		}
		stream.sources = [];
		stream.next_time = 0;
	}

	function detach_stream(stream) {
		if (!stream) {
			return;
		}
		detach_stream_sources(stream);
		stream.paused_chunks = [];
		if (stream.gain) {
			stream.gain.disconnect();
			stream.gain = null;
		}
	}

	function schedule_stream_chunk(context, stream, buffer, offset) {
		const remaining = Math.max(0, buffer.duration - offset);
		if (remaining <= 0) {
			return;
		}
		const source = new AudioBufferSourceNode(context, {
			buffer: buffer,
			playbackRate: 1.0,
			loop: false,
			loopStart: 0,
			loopEnd: 0,
		});
		source.connect(stream.gain);
		const start_time = Math.max(context.currentTime + 0.01, stream.next_time);
		stream.next_time = start_time + remaining;
		const entry = {
			source: source,
			buffer: buffer,
			start_time: start_time,
			duration: remaining,
			offset: offset,
		};
		stream.sources.push(entry);
		source.onended = () => {
			const pos = stream.sources.indexOf(entry);
			if (pos >= 0) {
				stream.sources.splice(pos, 1);
			}
			source.disconnect();
			if (stream.eof && stream.sources.length === 0 &&
				stream.paused_chunks.length === 0) {
				stream.active = false;
			}
		};
		source.start(start_time, offset);
	}

	function unlock(device) {
		if (device.closing) {
			return;
		}
		if (device.banks.length === 0 && device.streams.length === 0) {
			return;
		}
		if (!device.context) {
			device.context = new Context({ latencyHint: "interactive" });
			for (const voice of device.voices) {
				if (voice.active) {
					start(device, voice);
				}
			}
		}
		if (device.suspended) {
			suspend_context(device);
		} else if (device.context.state !== "running") {
			resume_context(device);
		}
	}

	Module.labradorAudio = {
		devices: [],

		open() {
			const device = {
				context: null,
				resume_pending: null,
				suspend_pending: null,
				close_pending: null,
				closing: false,
				suspended: false,
				banks: [],
				bank_error: null,
				voices: [],
				streams: [],
				listener: null,
			};
			if (usable && typeof window !== "undefined") {
				device.listener = (event) => {
					if (grants_activation(event)) {
						unlock(device);
					}
				};
				for (const name of gestures) {
					window.addEventListener(name, device.listener, true);
				}
			}
			this.devices.push(device);
			return this.devices.length - 1;
		},

		close(id) {
			const device = this.devices[id];
			device.closing = true;
			if (device.listener) {
				for (const name of gestures) {
					window.removeEventListener(name, device.listener, true);
				}
			}
			// Teardown finishes whatever one voice answers: a stop() refused
			// for a reason detach() does not expect must not leave the other
			// voices sounding, the context open or the slot taken.
			for (const voice of device.voices) {
				try {
					detach(voice);
				} catch (ignored) {
				}
			}
			for (const stream of device.streams) {
				try {
					detach_stream(stream);
				} catch (ignored) {
				}
			}
			try {
				if (device.context) {
					device.close_pending = device.context.close();
				}
			} finally {
				this.devices[id] = null;
			}
		},

		add_bank(id) {
			const device = this.devices[id];
			const bank = device.banks.length;
			device.bank_error = null;
			try {
				device.banks.push([]);
				if (device.listener && typeof navigator !== "undefined" &&
					navigator.userActivation && navigator.userActivation.hasBeenActive) {
					unlock(device);
				}
				return bank;
			} catch (refused) {
				device.banks.length = bank;
				device.bank_error = String(refused?.message ?? refused);
				return -1;
			}
		},

		add_wave(id, bank, channels, rate, frames, samples, loop_start,
			loop_length) {
			const device = this.devices[id];
			try {
				const wave = {
					buffer: null,
					duration: frames / rate,
					has_region: loop_length > 0,
					loop_start: loop_length > 0 ? loop_start / rate : 0,
					loop_end: loop_length > 0 ? (loop_start + loop_length) / rate
						: frames / rate,
				};
				if (usable && frames > 0) {
					wave.buffer = new AudioBuffer({
						length: frames,
						numberOfChannels: channels,
						sampleRate: rate,
					});
					const first = samples >>> 1;
					for (let channel = 0; channel < channels; channel++) {
						const out = wave.buffer.getChannelData(channel);
						for (let frame = 0; frame < frames; frame++) {
							out[frame] = HEAP16[first + frame * channels + channel] / 32768;
						}
					}
				}
				device.banks[bank].push(wave);
				return 1;
			} catch (refused) {
				// Roll back the pending bank for buffer construction, channel
				// copy and publication failures alike. The C++ name table has
				// not committed this bank yet.
				device.banks.length = bank;
				device.bank_error = String(refused?.message ?? refused);
				return 0;
			}
		},

		play_wave(id, bank, index, volume, rate, pan) {
			const device = this.devices[id];
			const wave = device.banks[bank][index];
			if (!device.context || device.suspended ||
				device.context.state !== "running" || !wave.buffer) {
				return;
			}
			const nodes = connect(device, wave, volume, rate, pan, false);
			nodes.source.onended = () => {
				nodes.source.disconnect();
				nodes.gain.disconnect();
				nodes.panner.disconnect();
			};
			nodes.source.start();
		},

		create_voice(id, bank, index) {
			const device = this.devices[id];
			device.voices.push({
				bank: bank,
				wave: index,
				volume: 1,
				rate: 1,
				pan: 0,
				loop: false,
				active: false,
				ended: false,
				offset: 0,
				started_at: 0,
				source: null,
				gain: null,
				panner: null,
			});
			return device.voices.length - 1;
		},

		play(id, index, loop) {
			const device = this.devices[id];
			const voice = device.voices[index];
			detach(voice);
			voice.loop = loop !== 0;
			voice.offset = 0;
			voice.ended = false;
			voice.active = true;
			start(device, voice);
		},

		stop(id, index) {
			const voice = this.devices[id].voices[index];
			detach(voice);
			voice.offset = 0;
			voice.active = false;
		},

		exit_loop(id, index) {
			const device = this.devices[id];
			const voice = device.voices[index];
			if (voice.source) {
				voice.offset = position(device, voice);
				voice.started_at = device.context.currentTime;
				voice.source.loop = false;
			}
			voice.loop = false;
		},

		pause(id, index) {
			const device = this.devices[id];
			const voice = device.voices[index];
			voice.offset = position(device, voice);
			detach(voice);
			voice.active = false;
		},

		resume(id, index) {
			const device = this.devices[id];
			const voice = device.voices[index];
			voice.active = true;
			start(device, voice);
		},

		set_volume(id, index, volume) {
			const voice = this.devices[id].voices[index];
			voice.volume = volume;
			if (voice.gain) {
				voice.gain.gain.value = volume;
			}
		},

		set_rate(id, index, rate) {
			const device = this.devices[id];
			const voice = device.voices[index];
			if (voice.source) {
				voice.offset = position(device, voice);
				voice.started_at = device.context.currentTime;
				voice.source.playbackRate.value = rate;
			}
			voice.rate = rate;
		},

		set_pan(id, index, pan) {
			const voice = this.devices[id].voices[index];
			voice.pan = pan;
			if (voice.panner) {
				voice.panner.pan.value = pan;
			}
		},

		ended(id, index) {
			const voice = this.devices[id].voices[index];
			const was = voice.ended;
			voice.ended = false;
			return was ? 1 : 0;
		},

		suspend(id) {
			const device = this.devices[id];
			device.suspended = true;
			if (device.context) {
				suspend_context(device);
			}
		},

		resume_device(id) {
			const device = this.devices[id];
			device.suspended = false;
			if (device.context) {
				resume_context(device);
			}
		},

		add_stream(id, sample_rate) {
			const device = this.devices[id];
			const index = device.streams.length;
			const stream = {
				gain: null,
				sources: [],
				paused_chunks: [],
				next_time: 0,
				sample_rate: sample_rate,
				volume: 1.0,
				active: false,
				paused: false,
				eof: false,
			};
			try {
				device.streams.push(stream);
				if (device.listener && typeof navigator !== "undefined" &&
					navigator.userActivation && navigator.userActivation.hasBeenActive) {
					unlock(device);
				}
				return index;
			} catch (refused) {
				device.streams.length = index;
				device.bank_error = String(refused?.message ?? refused);
				return -1;
			}
		},

		stream_close(id, index) {
			const device = this.devices[id];
			if (!device || !device.streams[index]) {
				return;
			}
			detach_stream(device.streams[index]);
			device.streams[index] = null;
		},

		stream_play(id, index, volume) {
			const device = this.devices[id];
			const stream = device.streams[index];
			stream.volume = volume;
			stream.active = true;
			stream.paused = false;
			stream.eof = false;
			stream.paused_chunks = [];
			if (stream.gain) {
				stream.gain.gain.value = volume;
			}
		},

		stream_stop(id, index) {
			const stream = this.devices[id].streams[index];
			detach_stream_sources(stream);
			stream.paused_chunks = [];
			stream.active = false;
			stream.paused = false;
			stream.eof = false;
		},

		stream_pause(id, index) {
			const device = this.devices[id];
			const stream = device.streams[index];
			const now = device.context ? device.context.currentTime : 0;
			const saved = [];
			for (const item of stream.sources) {
				const end_time = item.start_time + item.duration;
				if (end_time > now) {
					const elapsed = Math.max(0, now - item.start_time);
					saved.push({
						buffer: item.buffer,
						offset: item.offset + elapsed,
					});
				}
			}
			detach_stream_sources(stream);
			stream.paused_chunks = saved;
			if (stream.eof && saved.length === 0) {
				stream.active = false;
				stream.paused = false;
			} else {
				stream.paused = true;
			}
		},

		stream_resume(id, index) {
			const device = this.devices[id];
			const stream = device.streams[index];
			stream.paused = false;
			stream.next_time = 0;
			if (device.context && stream.paused_chunks.length > 0) {
				if (!stream.gain) {
					stream.gain = new GainNode(device.context, { gain: stream.volume });
					stream.gain.connect(device.context.destination);
				}
				const to_restore = stream.paused_chunks;
				stream.paused_chunks = [];
				for (const saved of to_restore) {
					schedule_stream_chunk(device.context, stream,
						saved.buffer, saved.offset);
				}
			} else {
				stream.paused_chunks = [];
			}
			if (stream.eof && stream.sources.length === 0) {
				stream.active = false;
			}
		},

		stream_volume(id, index, volume) {
			const stream = this.devices[id].streams[index];
			stream.volume = volume;
			if (stream.gain) {
				stream.gain.gain.value = volume;
			}
		},

		stream_needs_frames(id, index) {
			const device = this.devices[id];
			const stream = device.streams[index];
			if (!stream || !device.context || device.suspended || !stream.active ||
				stream.paused || stream.eof) {
				return 0;
			}
			return (stream.next_time - device.context.currentTime) < 0.25 ? 1 : 0;
		},

		stream_push(id, index, left_ptr, right_ptr, frames, is_eof) {
			const device = this.devices[id];
			const stream = device.streams[index];
			if (!stream || !device.context || !stream.active || stream.paused) {
				return;
			}
			const context = device.context;
			if (!stream.gain) {
				stream.gain = new GainNode(context, { gain: stream.volume });
				stream.gain.connect(context.destination);
			}
			if (frames > 0) {
				const buffer = new AudioBuffer({
					length: frames,
					numberOfChannels: 2,
					sampleRate: stream.sample_rate,
				});
				const left_index = left_ptr >>> 2;
				const right_index = right_ptr >>> 2;
				buffer.getChannelData(0).set(
					HEAPF32.subarray(left_index, left_index + frames));
				buffer.getChannelData(1).set(
					HEAPF32.subarray(right_index, right_index + frames));
				schedule_stream_chunk(context, stream, buffer, 0);
			}
			if (is_eof) {
				stream.eof = true;
				if (stream.sources.length === 0 &&
					stream.paused_chunks.length === 0) {
					stream.active = false;
				}
			}
		},

		stream_finished(id, index) {
			const stream = this.devices[id].streams[index];
			return (!stream || (!stream.active && stream.eof)) ? 1 : 0;
		},
	};
});

EM_JS(int, labrador_audio_open, (), {
	return Module.labradorAudio.open();
});

EM_JS(void, labrador_audio_close, (int device), {
	Module.labradorAudio.close(device);
});

EM_JS(int, labrador_audio_add_bank, (int device), {
	return Module.labradorAudio.add_bank(device);
});

EM_JS(int, labrador_audio_add_wave, (int device, int bank, int channels,
	int rate, int frames, const short* samples, int loop_start,
	int loop_length), {
	return Module.labradorAudio.add_wave(device, bank, channels, rate, frames,
		samples, loop_start, loop_length);
});

EM_JS_DEPS(labrador_audio_bank_error_length, "$lengthBytesUTF8");
EM_JS(int, labrador_audio_bank_error_length, (int device), {
	return lengthBytesUTF8(Module.labradorAudio.devices[device].bank_error ||
		"Web Audio refused the decoded wave data");
});

EM_JS_DEPS(labrador_audio_bank_error_copy, "$stringToUTF8");
EM_JS(void, labrador_audio_bank_error_copy, (int device, char* output, int bytes), {
	stringToUTF8(Module.labradorAudio.devices[device].bank_error ||
		"Web Audio refused the decoded wave data", output, bytes);
});

EM_JS(void, labrador_audio_play_wave, (int device, int bank, int wave,
	double volume, double rate, double pan), {
	Module.labradorAudio.play_wave(device, bank, wave, volume, rate, pan);
});

EM_JS(int, labrador_audio_create_voice, (int device, int bank, int wave), {
	return Module.labradorAudio.create_voice(device, bank, wave);
});

EM_JS(void, labrador_audio_voice_play, (int device, int voice, int loop), {
	Module.labradorAudio.play(device, voice, loop);
});

EM_JS(void, labrador_audio_voice_stop, (int device, int voice), {
	Module.labradorAudio.stop(device, voice);
});

EM_JS(void, labrador_audio_voice_exit_loop, (int device, int voice), {
	Module.labradorAudio.exit_loop(device, voice);
});

EM_JS(void, labrador_audio_voice_pause, (int device, int voice), {
	Module.labradorAudio.pause(device, voice);
});

EM_JS(void, labrador_audio_voice_resume, (int device, int voice), {
	Module.labradorAudio.resume(device, voice);
});

EM_JS(void, labrador_audio_voice_volume, (int device, int voice,
	double volume), {
	Module.labradorAudio.set_volume(device, voice, volume);
});

EM_JS(void, labrador_audio_voice_rate, (int device, int voice, double rate), {
	Module.labradorAudio.set_rate(device, voice, rate);
});

EM_JS(void, labrador_audio_voice_pan, (int device, int voice, double pan), {
	Module.labradorAudio.set_pan(device, voice, pan);
});

EM_JS(int, labrador_audio_voice_ended, (int device, int voice), {
	return Module.labradorAudio.ended(device, voice);
});

EM_JS(void, labrador_audio_suspend, (int device), {
	Module.labradorAudio.suspend(device);
});

EM_JS(void, labrador_audio_resume, (int device), {
	Module.labradorAudio.resume_device(device);
});

EM_JS(int, labrador_audio_add_stream, (int device, int sample_rate), {
	return Module.labradorAudio.add_stream(device, sample_rate);
});

EM_JS(void, labrador_audio_stream_close, (int device, int stream), {
	Module.labradorAudio.stream_close(device, stream);
});

EM_JS(void, labrador_audio_stream_play, (int device, int stream, double volume), {
	Module.labradorAudio.stream_play(device, stream, volume);
});

EM_JS(void, labrador_audio_stream_stop, (int device, int stream), {
	Module.labradorAudio.stream_stop(device, stream);
});

EM_JS(void, labrador_audio_stream_pause, (int device, int stream), {
	Module.labradorAudio.stream_pause(device, stream);
});

EM_JS(void, labrador_audio_stream_resume, (int device, int stream), {
	Module.labradorAudio.stream_resume(device, stream);
});

EM_JS(void, labrador_audio_stream_volume, (int device, int stream,
	double volume), {
	Module.labradorAudio.stream_volume(device, stream, volume);
});

EM_JS(int, labrador_audio_stream_needs_frames, (int device, int stream), {
	return Module.labradorAudio.stream_needs_frames(device, stream);
});

EM_JS(void, labrador_audio_stream_push, (int device, int stream,
	const float* left, const float* right, int frames, int is_eof), {
	Module.labradorAudio.stream_push(device, stream, left, right, frames,
		is_eof);
});

EM_JS(int, labrador_audio_stream_finished, (int device, int stream), {
	return Module.labradorAudio.stream_finished(device, stream);
});

namespace labrador
{
	namespace
	{
		// The one place this backend spells the container; xaudio2/ spells
		// it the same way in its own copy.
		std::string container_path(const std::string& directory,
			const std::string& name)
		{
			return directory + name + ".xwb";
		}

		// DirectXTK's mapping, so a pitch sounds the same on both backends:
		// XAudio2SemitonesToFrequencyRatio(pitch * 12), which is 2^pitch.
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
		WaveTables tables;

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
			if (!handle.valid() ||
				static_cast<size_t>(handle.index()) >= this->streams.size())
			{
				throw std::out_of_range(
					"AudioDevice stream handle is out of range.");
			}
			WebStream& entry = this->streams[static_cast<size_t>(handle.index())];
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
				return;
			}
			if (labrador_audio_stream_needs_frames(this->device, index) == 0)
			{
				return;
			}

			if (this->stream_interleaved.empty())
			{
				this->stream_interleaved.resize(
					static_cast<size_t>(stream_chunk_frames) * 2u, 0.0f);
				this->stream_left.resize(static_cast<size_t>(stream_chunk_frames), 0.0f);
				this->stream_right.resize(static_cast<size_t>(stream_chunk_frames), 0.0f);
			}

			while (labrador_audio_stream_needs_frames(this->device, index) != 0)
			{
				int got = entry.decoder.read_interleaved_stereo_float(
					this->stream_interleaved.data(), stream_chunk_frames);
				bool reached_eof = false;
				if (got == 0)
				{
					if (entry.looping && entry.decoder.rewind())
					{
						got = entry.decoder.read_interleaved_stereo_float(
							this->stream_interleaved.data(), stream_chunk_frames);
					}
					if (got == 0)
					{
						reached_eof = true;
					}
				}
				for (int i = 0; i < got; ++i)
				{
					this->stream_left[static_cast<size_t>(i)] =
						this->stream_interleaved[static_cast<size_t>(i) * 2u];
					this->stream_right[static_cast<size_t>(i)] =
						this->stream_interleaved[static_cast<size_t>(i) * 2u + 1u];
				}
				labrador_audio_stream_push(this->device, index,
					this->stream_left.data(), this->stream_right.data(),
					got, reached_eof ? 1 : 0);
				if (reached_eof)
				{
					if (labrador_audio_stream_finished(this->device, index) != 0)
					{
						entry.state = SoundState::stopped;
					}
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

		VoiceRecord& voice(VoiceHandle handle)
		{
			return this->tables.voice(handle);
		}

		// DirectXTK's auto-stop: a playing voice whose wave has run out
		// answers stopped from the next question anybody asks about it.
		VoiceRecord& settled(VoiceHandle handle)
		{
			VoiceRecord& state = this->voice(handle);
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
		const std::string path = container_path(directory, name);

		WaveBankData data;
		try
		{
			data = read_xwb_file(path);
		}
		catch (const std::bad_alloc&)
		{
			// Out of memory is not a missing container, and turned into the
			// runtime_error below it would be handled as an absent optional
			// bank: silence and a warning instead of a stop (audio_device.h).
			throw;
		}
		catch (const std::exception& unread)
		{
			// The seam's two failures are told apart by type, and the reader's
			// "no file" is an out_of_range - which here would read as a content
			// bug and defeat the optional-bank substitution. Anything else the
			// reader could not do is the container not being there or not
			// being readable, and the reader's own words say which.
			throw std::runtime_error("Failed to open wave bank: " +
				std::string(unread.what()));
		}

		std::vector<std::string> names;
		names.reserve(data.waves.size());
		for (const WaveData& wave : data.waves)
		{
			names.push_back(wave.name);
		}

		// Every name the definition lists, checked at load and in the same
		// words as xaudio2/, for the reason that file gives.
		for (const std::string& wave_name : wave_names)
		{
			if (std::find(names.begin(), names.end(), wave_name) == names.end())
			{
				throw std::out_of_range("Wave bank '" + path +
					"' has no wave named '" + wave_name + "'.");
			}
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

	AudioDevice::VoiceHandle AudioDevice::create_voice(WaveBankHandle bank,
		int wave_index)
	{
		this->impl_->tables.check_voice_wave(bank, wave_index);
		this->impl_->tables.reserve_voice();

		const int voice = labrador_audio_create_voice(this->impl_->device,
			bank.index(), wave_index);
		this->impl_->tables.add_voice(VoiceRecord{ bank,
			wave_index, SoundState::stopped, false });
		return VoiceHandle(voice);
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
		VoiceRecord& state = this->impl_->settled(voice);
		const int device = this->impl_->device;

		// The levels first, as xaudio2/ sets them before Play.
		labrador_audio_voice_volume(device, voice.index(), volume);
		labrador_audio_voice_rate(device, voice.index(), playback_rate(pitch));
		labrador_audio_voice_pan(device, voice.index(), pan);

		// DirectXTK's Play: a paused voice resumes where it was and keeps its
		// loop, a playing one is left alone, and only a stopped one starts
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
		VoiceRecord& state = this->impl_->settled(voice);

		// DirectXTK's three branches in its order; the top of this file says
		// where the third one parts from what XAudio2 does.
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
		VoiceRecord& state = this->impl_->settled(voice);
		if (state.state == SoundState::playing)
		{
			labrador_audio_voice_pause(this->impl_->device, voice.index());
			state.state = SoundState::paused;
		}
	}

	void AudioDevice::resume_voice(VoiceHandle voice) const
	{
		VoiceRecord& state = this->impl_->settled(voice);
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
		if (!stream.valid() ||
			static_cast<size_t>(stream.index()) >= this->impl_->streams.size())
		{
			throw std::out_of_range(
				"AudioDevice stream handle is out of range.");
		}
		Impl::WebStream& entry =
			this->impl_->streams[static_cast<size_t>(stream.index())];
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
}
