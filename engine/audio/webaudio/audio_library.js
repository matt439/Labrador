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

		function stop_one_shot(entry) {
			const nodes = entry.nodes;
			nodes.source.onended = null;
			try {
				nodes.source.stop();
			} catch (refused) {
				if (refused.name !== "InvalidStateError") {
					throw refused;
				}
			}
			nodes.source.disconnect();
			nodes.gain.disconnect();
			nodes.panner.disconnect();
		}

		function start(device, voice) {
			const wave = device.banks[voice.bank][voice.wave];
			if (!device.context || voice.source) {
				return;
			}
			if (device.context.state === "closed") {
				if (!voice.loop) {
					voice.offset = 0;
					voice.ended = true;
					voice.active = false;
				}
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
			if (device.closing || device.resume_pending || !device.context ||
				device.context.state === "running" || device.context.state === "closed") {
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

		function unlock(device) {
			if (device.closing) {
				return;
			}
			if (device.banks.length === 0 && device.streams.length === 0) {
				return;
			}
			if (!device.context) {
				device.context = new Context({ latencyHint: "interactive" });
				if (!device.suspended) {
					for (const voice of device.voices) {
						if (voice && voice.active) {
							start(device, voice);
						}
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

			unlock(device) {
				unlock(device);
			},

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
					one_shots: [],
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
					if (!voice) {
						continue;
					}
					try {
						detach(voice);
					} catch (ignored) {
					}
				}
				for (const entry of device.one_shots) {
					try {
						stop_one_shot(entry);
					} catch (ignored) {
					}
				}
				device.one_shots = [];
				for (const stream of device.streams) {
					try {
						if (this.detach_stream) {
							this.detach_stream(stream);
						}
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

			close_bank(id, bank) {
				const device = this.devices[id];
				if (!device) {
					return;
				}
				for (let i = 0; i < device.voices.length; i++) {
					const voice = device.voices[i];
					if (voice && voice.bank === bank) {
						try {
							detach(voice);
						} catch (ignored) {
						}
						device.voices[i] = null;
					}
				}
				for (let i = device.one_shots.length - 1; i >= 0; i--) {
					const entry = device.one_shots[i];
					if (entry.bank === bank) {
						device.one_shots.splice(i, 1);
						try {
							stop_one_shot(entry);
						} catch (ignored) {
						}
					}
				}
				if (bank >= 0 && bank < device.banks.length) {
					device.banks[bank] = null;
				}
			},

			destroy_voice(id, index) {
				const device = this.devices[id];
				if (!device) {
					return;
				}
				const voice = device.voices[index];
				if (!voice) {
					return;
				}
				try {
					detach(voice);
				} catch (ignored) {
				}
				device.voices[index] = null;
			},

			unlocked(id) {
				const device = this.devices[id];
				return (device && device.context &&
					device.context.state === "running") ? 1 : 0;
			},

			play_wave(id, bank, index, volume, rate, pan) {
				const device = this.devices[id];
				const wave = device.banks[bank][index];
				if (!device.context || device.suspended ||
					device.context.state !== "running" || !wave.buffer) {
					return;
				}
				const nodes = connect(device, wave, volume, rate, pan, false);
				const entry = { bank: bank, nodes: nodes };
				device.one_shots.push(entry);
				nodes.source.onended = () => {
					const pos = device.one_shots.indexOf(entry);
					if (pos >= 0) {
						device.one_shots.splice(pos, 1);
					}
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
					if (device.context.state !== "closed") {
						for (const voice of device.voices) {
							if (voice && voice.active && !voice.source) {
								start(device, voice);
							}
						}
					}
				}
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

	labrador_audio_close_bank: function(device, bank) {
		Module.labradorAudio.close_bank(device, bank);
	},

	labrador_audio_destroy_voice: function(device, voice) {
		Module.labradorAudio.destroy_voice(device, voice);
	},

	labrador_audio_unlocked: function(device) {
		return Module.labradorAudio.unlocked(device);
	},
});
