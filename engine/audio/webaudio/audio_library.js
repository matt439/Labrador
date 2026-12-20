// Web Audio backend runtime library (linked via --js-library in
// engine/CMakeLists.txt). All internal helpers stay scoped inside
// labrador_audio_install so Emscripten's library emitter serializes the
// complete runtime without dropping closure helpers, and Node tests can load
// this file directly via addToLibrary().
addToLibrary({
	labrador_audio_install: function() {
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
	},

	labrador_audio_open: function() {
		return Module.labradorAudio.open();
	},

	labrador_audio_close: function(device) {
		Module.labradorAudio.close(device);
	},

	labrador_audio_add_bank: function(device) {
		return Module.labradorAudio.add_bank(device);
	},

	labrador_audio_add_wave: function(device, bank, channels, rate, frames,
		samples, loop_start, loop_length) {
		return Module.labradorAudio.add_wave(device, bank, channels, rate, frames,
			samples, loop_start, loop_length);
	},

	labrador_audio_bank_error_length__deps: ['$lengthBytesUTF8'],
	labrador_audio_bank_error_length: function(device) {
		return lengthBytesUTF8(Module.labradorAudio.devices[device].bank_error ||
			'Web Audio refused the decoded wave data');
	},

	labrador_audio_bank_error_copy__deps: ['$stringToUTF8'],
	labrador_audio_bank_error_copy: function(device, output, bytes) {
		stringToUTF8(Module.labradorAudio.devices[device].bank_error ||
			'Web Audio refused the decoded wave data', output, bytes);
	},

	labrador_audio_play_wave: function(device, bank, wave, volume, rate, pan) {
		Module.labradorAudio.play_wave(device, bank, wave, volume, rate, pan);
	},

	labrador_audio_create_voice: function(device, bank, wave) {
		return Module.labradorAudio.create_voice(device, bank, wave);
	},

	labrador_audio_voice_play: function(device, voice, loop) {
		Module.labradorAudio.play(device, voice, loop);
	},

	labrador_audio_voice_stop: function(device, voice) {
		Module.labradorAudio.stop(device, voice);
	},

	labrador_audio_voice_exit_loop: function(device, voice) {
		Module.labradorAudio.exit_loop(device, voice);
	},

	labrador_audio_voice_pause: function(device, voice) {
		Module.labradorAudio.pause(device, voice);
	},

	labrador_audio_voice_resume: function(device, voice) {
		Module.labradorAudio.resume(device, voice);
	},

	labrador_audio_voice_volume: function(device, voice, volume) {
		Module.labradorAudio.set_volume(device, voice, volume);
	},

	labrador_audio_voice_rate: function(device, voice, rate) {
		Module.labradorAudio.set_rate(device, voice, rate);
	},

	labrador_audio_voice_pan: function(device, voice, pan) {
		Module.labradorAudio.set_pan(device, voice, pan);
	},

	labrador_audio_voice_ended: function(device, voice) {
		return Module.labradorAudio.ended(device, voice);
	},

	labrador_audio_suspend: function(device) {
		Module.labradorAudio.suspend(device);
	},

	labrador_audio_resume: function(device) {
		Module.labradorAudio.resume_device(device);
	},

	labrador_audio_add_stream: function(device, sample_rate) {
		return Module.labradorAudio.add_stream(device, sample_rate);
	},

	labrador_audio_stream_close: function(device, stream) {
		Module.labradorAudio.stream_close(device, stream);
	},

	labrador_audio_stream_play: function(device, stream, volume) {
		Module.labradorAudio.stream_play(device, stream, volume);
	},

	labrador_audio_stream_stop: function(device, stream) {
		Module.labradorAudio.stream_stop(device, stream);
	},

	labrador_audio_stream_pause: function(device, stream) {
		Module.labradorAudio.stream_pause(device, stream);
	},

	labrador_audio_stream_resume: function(device, stream) {
		Module.labradorAudio.stream_resume(device, stream);
	},

	labrador_audio_stream_volume: function(device, stream, volume) {
		Module.labradorAudio.stream_volume(device, stream, volume);
	},

	labrador_audio_stream_needs_frames: function(device, stream) {
		return Module.labradorAudio.stream_needs_frames(device, stream);
	},

	labrador_audio_stream_push: function(device, stream, left_ptr, right_ptr,
		frames, is_eof) {
		Module.labradorAudio.stream_push(device, stream, left_ptr, right_ptr,
			frames, is_eof);
	},

	labrador_audio_stream_finished: function(device, stream) {
		return Module.labradorAudio.stream_finished(device, stream);
	},
});
