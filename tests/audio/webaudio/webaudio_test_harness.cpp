#include "tests/audio/webaudio/webaudio_test_harness.h"

#include <emscripten/em_js.h>

// Stands a recording Web Audio and a window in for the ones Node lacks, and
// sets the backend's script object aside so that the next device installs a
// new one that sees them. Sources are kept in the order they were created.
EM_JS(void, test_install_fake_web_audio, (), {
	const fake = {
		saved_audio: Module.labradorAudio,
		saved_window: Object.getOwnPropertyDescriptor(globalThis, "window"),
		now: 0,
		sources: [],
		gains: [],
		panners: [],
		buffers: [],
		listeners: [],
		non_finite: 0,
		refuse_buffer_at: -1,
		nan_duration: false,
	};
	class FakeParam {
		constructor(value) {
			this.value = value;
		}
		get value() {
			return this.stored;
		}
		set value(value) {
			if (!Number.isFinite(value)) {
				fake.non_finite++;
			}
			this.stored = value;
		}
	}
	class FakeNode {
		connect() {
		}
		disconnect() {
		}
	}
	globalThis.AudioContext = class {
		constructor() {
			this.state = "running";
			this.destination = new FakeNode();
		}
		get currentTime() {
			return fake.now;
		}
		suspend() {
			this.state = "suspended";
			return Promise.resolve();
		}
		resume() {
			this.state = "running";
			return Promise.resolve();
		}
		close() {
			this.state = "closed";
			return Promise.resolve();
		}
	};
	globalThis.AudioBuffer = class {
		constructor(options) {
			if (fake.buffers.length === fake.refuse_buffer_at) {
				fake.refuse_buffer_at = -1;
				throw new RangeError("recording AudioBuffer refused");
			}
			this.length = options.length;
			this.sampleRate = options.sampleRate;
			this.numberOfChannels = options.numberOfChannels;
			this.duration = fake.nan_duration
				? Number.NaN
				: (options.sampleRate > 0 ? options.length / options.sampleRate : 0);
			this.channels = [];
			for (let channel = 0; channel < options.numberOfChannels; channel++) {
				this.channels.push(new Float32Array(options.length));
			}
			fake.buffers.push(this);
		}
		getChannelData(channel) {
			return this.channels[channel];
		}
	};
	globalThis.AudioBufferSourceNode = class extends FakeNode {
		constructor(context, options) {
			super();
			this.buffer = options.buffer;
			this.loop = options.loop;
			this.loopStart = options.loopStart;
			this.loopEnd = options.loopEnd;
			this.playbackRate = new FakeParam(options.playbackRate);
			this.onended = null;
			this.offset = -1;
			fake.sources.push(this);
		}
		start(when, offset) {
			this.started_at = when === undefined ? fake.now : when;
			this.offset = offset === undefined ? 0 : offset;
		}
		stop() {
			this.stopped = true;
		}
	};
	globalThis.GainNode = class extends FakeNode {
		constructor(context, options) {
			super();
			this.gain = new FakeParam(options.gain);
			fake.gains.push(this);
		}
	};
	globalThis.StereoPannerNode = class extends FakeNode {
		constructor(context, options) {
			super();
			this.pan = new FakeParam(options.pan);
			fake.panners.push(this);
		}
	};
	Object.defineProperty(globalThis, "window", {
		value: {
			addEventListener(name, listener, capture) {
				fake.listeners.push({
					name: name,
					listener: listener,
					capture: capture,
				});
			},
			removeEventListener(name, listener) {
				fake.listeners = fake.listeners.filter((entry) =>
					!(entry.name === name && entry.listener === listener));
			},
		},
		configurable: true,
		writable: true,
	});
	Module.labradorAudio = undefined;
	globalThis.labradorFakeAudio = fake;
});

// Puts back what the install replaced. Every device made in between must be
// gone by now, because it is an index into the script object dropped here.
EM_JS(void, test_remove_fake_web_audio, (), {
	const fake = globalThis.labradorFakeAudio;
	Module.labradorAudio = fake.saved_audio;
	for (const name of ["AudioContext", "AudioBuffer", "AudioBufferSourceNode",
		"GainNode", "StereoPannerNode"]) {
		delete globalThis[name];
	}
	if (fake.saved_window) {
		Object.defineProperty(globalThis, "window", fake.saved_window);
	} else {
		delete globalThis.window;
	}
	delete globalThis.labradorFakeAudio;
});

// A keydown at the fake window: Escape, which grants no activation, or a
// letter, which does.
EM_JS(void, test_send_key, (int escape), {
	const event = { type: "keydown", key: escape ? "Escape" : "a" };
	for (const entry of globalThis.labradorFakeAudio.listeners.slice()) {
		if (entry.name === event.type) {
			entry.listener(event);
		}
	}
});

// Moves the fake context's clock on.
EM_JS(void, test_advance_clock, (double seconds), {
	globalThis.labradorFakeAudio.now += seconds;
});

// Fires onended for non-looping, non-stopped sources whose scheduled end has
// passed under the fake context clock.
EM_JS(void, test_finish_ended_sources, (), {
	const fake = globalThis.labradorFakeAudio;
	for (const node of fake.sources.slice()) {
		if (node.stopped || node.loop || typeof node.onended !== "function") {
			continue;
		}
		const duration = node.buffer?.duration;
		const remaining = Number.isFinite(duration) ? Math.max(0, duration - node.offset) : Number.NaN;
		if (Number.isFinite(remaining) && (node.started_at ?? 0) + remaining <= fake.now) {
			const ended = node.onended;
			node.onended = null;
			ended();
		}
	}
});

EM_JS(void, test_set_nan_buffer_duration, (int enabled), {
	globalThis.labradorFakeAudio.nan_duration = enabled !== 0;
});

EM_JS(int, test_source_count, (), {
	return globalThis.labradorFakeAudio.sources.length;
});

// One of a source node's values: 0 loop as 0 or 1, 1 loopStart, 2 loopEnd,
// 3 the offset it was started at, 4 its playback rate.
EM_JS(double, test_source_value, (int source, int which), {
	const node = globalThis.labradorFakeAudio.sources[source];
	return [node.loop ? 1 : 0, node.loopStart, node.loopEnd, node.offset,
		node.playbackRate.value][which];
});

// How many levels the fake nodes were handed that were not finite.
EM_JS(int, test_non_finite_levels, (), {
	return globalThis.labradorFakeAudio.non_finite;
});

// A gain node's gain, in the order the nodes were created.
EM_JS(double, test_gain_value, (int gain), {
	return globalThis.labradorFakeAudio.gains[gain].gain.value;
});

EM_JS(double, test_pan_value, (int panner), {
	return globalThis.labradorFakeAudio.panners[panner].pan.value;
});

EM_JS(double, test_source_sample, (int source, int channel, int frame), {
	return globalThis.labradorFakeAudio.sources[source].buffer.channels[channel][frame];
});

EM_JS(int, test_source_stopped, (int source), {
	return globalThis.labradorFakeAudio.sources[source].stopped ? 1 : 0;
});

EM_JS(void, test_refuse_buffer_after, (int count), {
	const fake = globalThis.labradorFakeAudio;
	fake.refuse_buffer_at = fake.buffers.length + count;
});

EM_JS(int, test_buffer_count, (), {
	return globalThis.labradorFakeAudio.buffers.length;
});

// How many capture-phase listeners the fake window holds for one event:
// 0 keydown, 1 mousedown, 2 pointerdown, 3 pointerup, 4 touchend. Any other
// number asks how many it holds for every other event together.
EM_JS(int, test_listener_count, (int which), {
	const gestures = ["keydown", "mousedown", "pointerdown", "pointerup",
		"touchend"];
	const listeners = globalThis.labradorFakeAudio.listeners;
	if (which >= 0 && which < gestures.length) {
		return listeners.filter((entry) => entry.name === gestures[which] &&
			entry.capture === true).length;
	}
	return listeners.filter((entry) => !gestures.includes(entry.name)).length;
});
