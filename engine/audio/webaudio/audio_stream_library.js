// Web Audio music-streaming runtime library (linked via --js-library in
// engine/CMakeLists.txt alongside audio_library.js). Internal helpers stay
// scoped inside labrador_audio_stream_install so Emscripten's library emitter
// serializes them cleanly without dropping closure helpers, and Node tests can
// load both files via addToLibrary().
addToLibrary({
	labrador_audio_stream_install: function() {
		const api = Module.labradorAudio;
		if (!api || api.stream_installed) {
			return;
		}
		api.stream_installed = true;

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
			if (!buffer || !Number.isFinite(buffer.duration) ||
				!Number.isFinite(offset) || !Number.isFinite(context.currentTime)) {
				return false;
			}
			const remaining = buffer.duration - offset;
			if (!Number.isFinite(remaining) || remaining <= 0) {
				return false;
			}
			const source = new AudioBufferSourceNode(context, {
				buffer: buffer,
				playbackRate: 1.0,
				loop: false,
				loopStart: 0,
				loopEnd: 0,
			});
			source.connect(stream.gain);
			const base_next = Number.isFinite(stream.next_time) ? stream.next_time : 0;
			const start_time = Math.max(context.currentTime + 0.01, base_next);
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
			return true;
		}

		api.detach_stream = detach_stream;

		api.add_stream = function(id, sample_rate) {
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
					this.unlock(device);
				}
				return index;
			} catch (refused) {
				device.streams.length = index;
				device.bank_error = String(refused?.message ?? refused);
				return -1;
			}
		};

		api.stream_close = function(id, index) {
			const device = this.devices[id];
			if (!device || !device.streams[index]) {
				return;
			}
			detach_stream(device.streams[index]);
			device.streams[index] = null;
		};

		api.stream_play = function(id, index, volume) {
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
		};

		api.stream_stop = function(id, index) {
			const stream = this.devices[id].streams[index];
			detach_stream_sources(stream);
			stream.paused_chunks = [];
			stream.active = false;
			stream.paused = false;
			stream.eof = false;
		};

		api.stream_pause = function(id, index) {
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
		};

		api.stream_resume = function(id, index) {
			const device = this.devices[id];
			const stream = device.streams[index];
			stream.paused = false;
			stream.next_time = 0;
			if (device.context && device.context.state !== "closed" &&
				stream.paused_chunks.length > 0) {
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
		};

		api.stream_volume = function(id, index, volume) {
			const stream = this.devices[id].streams[index];
			stream.volume = volume;
			if (stream.gain) {
				stream.gain.gain.value = volume;
			}
		};

		api.stream_needs_frames = function(id, index) {
			const device = this.devices[id];
			const stream = device.streams[index];
			if (!stream || !device.context || device.context.state === "closed" ||
				device.suspended || !stream.active || stream.paused || stream.eof) {
				return 0;
			}
			return (stream.next_time - device.context.currentTime) < 0.25 ? 1 : 0;
		};

		api.stream_push = function(id, index, left_ptr, right_ptr, frames, is_eof) {
			const device = this.devices[id];
			const stream = device.streams[index];
			if (!stream || !device.context || device.context.state === "closed" ||
				!stream.active || stream.paused) {
				return 0;
			}
			const context = device.context;
			if (!stream.gain) {
				stream.gain = new GainNode(context, { gain: stream.volume });
				stream.gain.connect(context.destination);
			}
			let scheduled = true;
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
				scheduled = schedule_stream_chunk(context, stream, buffer, 0);
			}
			if (is_eof) {
				stream.eof = true;
				if (stream.sources.length === 0 &&
					stream.paused_chunks.length === 0) {
					stream.active = false;
				}
			}
			return scheduled ? 1 : 0;
		};

		api.stream_finished = function(id, index) {
			const stream = this.devices[id].streams[index];
			return (!stream || (!stream.active && stream.eof)) ? 1 : 0;
		};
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
		return Module.labradorAudio.stream_push(device, stream, left_ptr,
			right_ptr, frames, is_eof);
	},

	labrador_audio_stream_finished: function(device, stream) {
		return Module.labradorAudio.stream_finished(device, stream);
	},
});
