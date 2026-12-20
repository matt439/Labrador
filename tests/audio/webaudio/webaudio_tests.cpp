#include <doctest/doctest.h>

#include "engine/assets/sound_bank_loader.h"
#include "engine/audio/audio_device.h"
#include "engine/audio/audio_resources.h"
#include "engine/audio/sound_bank.h"
#include "engine/audio/wave_data.h"
#include "engine/audio/webaudio/wave_limits.h"

#include <emscripten/em_js.h>

#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace labrador;

// The Web Audio backend where there is no Web Audio, which is Node.
//
// COMPILED WHEN THE BACKEND IS webaudio, and that is a browser build, whose
// tests run under Node. There the device has no AudioContext and never will,
// so these cases are everything engine/audio/webaudio/ answers without a
// sound: the container read through the engine's reader, the two throws the
// seam tells apart by type, and DirectXTK's state transitions, which this
// backend keeps on the C++ side so that what a game is told does not wait on
// the browser. What reaches a speaker needs a page and a person;
// samples/audio/README.md owns playback.
//
// The bank is the audio sample's tones.xwb, which this folder's CMakeLists
// copies beside the executable for xwb_file_tests.cpp.
//
// THE LAST CASES GIVE THE BACKEND A WEB AUDIO THAT RECORDS, because what it
// does with a wave's loop region happens only once a context exists: the
// region goes to the source node as seconds, and a paused voice's position is
// folded back into it. The stand-in below is constructors that keep what they
// were handed and a clock the case moves by hand. It holds this backend's
// arithmetic and the values it passes; it says nothing about what a browser
// plays from them. Their bank is content/loop_region.xwb, which
// content/make_loop_bank.py writes and describes. The stand-in's levels also
// count every value that is not finite: a browser's AudioParam and node
// options are WebIDL floats and throw a TypeError on one, so a level case
// asserts that none arrived.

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

namespace
{
	const std::vector<std::string> tone_names = { "ping", "chime", "drone" };

	// loop_region.xwb, at 8,000 Hz: `looped` is 4,000 frames looping frames
	// 1,000 to 3,000, and `whole` is 2,000 frames with no region.
	const std::vector<std::string> loop_names = { "looped", "whole" };

	constexpr int source_loop = 0;
	constexpr int source_loop_start = 1;
	constexpr int source_loop_end = 2;
	constexpr int source_offset = 3;
	constexpr int source_rate = 4;

	// The recording Web Audio for one case's length, so that every other
	// case in the suite still runs where there is none. Declare it before the
	// AudioDevice it serves: the device has to be destroyed first.
	struct FakeWebAudio
	{
		FakeWebAudio()
		{
			test_install_fake_web_audio();
		}

		~FakeWebAudio()
		{
			test_remove_fake_web_audio();
		}

		FakeWebAudio(const FakeWebAudio&) = delete;
		FakeWebAudio& operator=(const FakeWebAudio&) = delete;
	};

	struct Fixture
	{
		AudioDevice device;
		AudioDevice::WaveBankHandle wave_bank;
		std::unique_ptr<SoundBank> bank;

		Fixture()
		{
			SoundBankDefinition definition;
			definition.source_path = "tones.json";
			definition.waves = tone_names;
			definition.effects = {
				SoundBankDefinition::Effect{ "drone_loop", "drone" },
				SoundBankDefinition::Effect{ "ping_once", "ping" }
			};

			this->wave_bank = this->device.open_wave_bank("./content/",
				"tones", definition.waves);
			this->bank = build_sound_bank(&this->device, this->wave_bank,
				definition);
		}
	};

	WaveBankData memory_bank_data()
	{
		WaveData looped;
		looped.name = "looped";
		looped.channels = 2;
		looped.sample_rate = 8000;
		looped.loop_start = 1;
		looped.loop_length = 2;
		looped.samples = { -32768, 32767, -16384, 16384, 0, 8192, 16384, -8192 };
		WaveData whole;
		whole.name = "whole";
		whole.channels = 1;
		whole.sample_rate = 8000;
		whole.loop_start = std::numeric_limits<uint32_t>::max();
		whole.samples = { -8192, 8192 };
		WaveBankData data;
		data.name = "generated_pcm";
		data.waves.push_back(std::move(looped));
		data.waves.push_back(std::move(whole));
		return data;
	}
}

TEST_CASE("a bank is read from its container, and its order is the file's")
{
	AudioDevice device;

	// Listed out of order on purpose: the index is where the wave sits in
	// the container, not where the definition happened to name it.
	const AudioDevice::WaveBankHandle bank = device.open_wave_bank(
		"./content/", "tones", { "drone", "ping" });

	CHECK(device.wave_index(bank, "ping") == 0);
	CHECK(device.wave_index(bank, "chime") == 1);
	CHECK(device.wave_index(bank, "drone") == 2);
	CHECK(device.wave_index(bank, "thud") == -1);
}

TEST_CASE("a missing container and a missing wave are different throws")
{
	AudioDevice device;

	// runtime_error, which is what ResourceLoader catches to substitute a
	// silent bank for an optional one - even though the engine's reader says
	// "no file" with an out_of_range, which this backend must not pass on.
	CHECK_THROWS_AS(device.open_wave_bank("./content/", "absent", tone_names),
		std::runtime_error);
	try
	{
		device.open_wave_bank("./content/", "absent", tone_names);
	}
	catch (const std::out_of_range&)
	{
		FAIL("a missing container read as a content bug");
	}
	catch (const std::runtime_error& error)
	{
		CHECK(std::string(error.what()).find("absent.xwb") !=
			std::string::npos);
	}

	// out_of_range, the content bug: the container is there and does not
	// hold a wave the definition names.
	CHECK_THROWS_AS(device.open_wave_bank("./content/", "tones",
		{ "ping", "thud" }), std::out_of_range);
}

TEST_CASE("a wave or a voice the bank does not hold is refused")
{
	AudioDevice device;
	const AudioDevice::WaveBankHandle bank = device.open_wave_bank(
		"./content/", "tones", tone_names);

	CHECK_THROWS_AS(device.create_voice(bank, 3), std::out_of_range);
	CHECK_THROWS_AS(device.create_voice(bank, -1), std::out_of_range);
	CHECK_THROWS_AS(device.play_wave(bank, 3, 1.0f, 0.0f, 0.0f),
		std::out_of_range);
	CHECK_THROWS_AS(device.voice_state(AudioDevice::VoiceHandle()),
		std::out_of_range);
	CHECK_THROWS_AS(device.wave_index(AudioDevice::WaveBankHandle(), "ping"),
		std::out_of_range);

	// And one that it does hold plays without a sound to play through.
	CHECK_NOTHROW(device.play_wave(bank, 0, 1.0f, 0.5f, -0.5f));
}

TEST_CASE("a voice moves through DirectXTK's states with no context behind it")
{
	const Fixture fixture;
	const SoundBank::EffectHandle drone =
		fixture.bank->resolve_effect("drone_loop");

	CHECK(fixture.bank->effect_state(drone) == SoundState::stopped);

	fixture.bank->play_effect(drone, true, 0.5f, 0.25f, -0.5f);
	CHECK(fixture.bank->effect_state(drone) == SoundState::playing);
	CHECK(fixture.bank->is_effect_looping(drone));

	fixture.bank->pause_effect(drone);
	CHECK(fixture.bank->effect_state(drone) == SoundState::paused);

	// Pausing a paused voice changes nothing, and neither does resuming a
	// playing one.
	fixture.bank->pause_effect(drone);
	CHECK(fixture.bank->effect_state(drone) == SoundState::paused);

	// Play on a paused voice resumes it and keeps its loop, whatever loop
	// it is asked for, which is DirectXTK's Play.
	fixture.bank->play_effect(drone, false);
	CHECK(fixture.bank->effect_state(drone) == SoundState::playing);
	CHECK(fixture.bank->is_effect_looping(drone));

	fixture.bank->resume_effect(drone);
	CHECK(fixture.bank->effect_state(drone) == SoundState::playing);

	fixture.bank->set_effect_volume(drone, 0.75f);
	fixture.bank->set_effect_pitch(drone, -1.0f);
	fixture.bank->set_effect_pan(drone, 1.0f);
	CHECK(fixture.bank->effect_state(drone) == SoundState::playing);

	// Not immediate on a looping voice: the loop ends and the pass plays on.
	fixture.bank->stop_effect(drone);
	CHECK(fixture.bank->effect_state(drone) == SoundState::playing);
	CHECK_FALSE(fixture.bank->is_effect_looping(drone));

	fixture.bank->stop_effect(drone, true);
	CHECK(fixture.bank->effect_state(drone) == SoundState::stopped);

	// A stopped voice resumes nothing, and plays again from the start with
	// the loop it is now asked for.
	fixture.bank->resume_effect(drone);
	CHECK(fixture.bank->effect_state(drone) == SoundState::stopped);
	fixture.bank->play_effect(drone, false);
	CHECK(fixture.bank->effect_state(drone) == SoundState::playing);
	CHECK_FALSE(fixture.bank->is_effect_looping(drone));
}

TEST_CASE("a playing voice keeps the loop it was started with")
{
	const Fixture fixture;
	const SoundBank::EffectHandle ping =
		fixture.bank->resolve_effect("ping_once");

	fixture.bank->play_effect(ping, false);
	fixture.bank->play_effect(ping, true);
	CHECK(fixture.bank->effect_state(ping) == SoundState::playing);
	CHECK_FALSE(fixture.bank->is_effect_looping(ping));

	// With no clock, a voice that is not looping never reaches its end, so
	// it answers playing until it is stopped - the same answer the null
	// backend gives, for the same reason.
	fixture.bank->stop_effect(ping);
	CHECK(fixture.bank->effect_state(ping) == SoundState::playing);
}

TEST_CASE("group volume calls are accepted and leave each voice's state alone")
{
	// The group arithmetic is SoundBank's, above the seam, so all this
	// backend sees is the product through the verbs it already has - and
	// a paused voice taking a new level is one of them. This device keeps no
	// level a test can read back; null_tests.cpp pins the products.
	AudioDevice device;
	SoundBankDefinition definition;
	definition.source_path = "tones.json";
	definition.waves = tone_names;
	definition.effects = {
		SoundBankDefinition::Effect{ "drone_loop", "drone" }
	};
	const AudioDevice::WaveBankHandle wave_bank = device.open_wave_bank(
		"./content/", "tones", definition.waves);

	AudioResources resources;
	resources.add_sound_bank("tones",
		build_sound_bank(&device, wave_bank, definition));
	SoundBank* bank = resources.sound_bank("tones");
	const AudioResources::SoundGroupHandle music =
		resources.add_sound_group("music");

	const SoundBank::WaveHandle ping = bank->resolve_wave("ping");
	const SoundBank::EffectHandle drone = bank->resolve_effect("drone_loop");
	CHECK_NOTHROW(bank->set_wave_group(ping, music));
	CHECK_NOTHROW(bank->set_effect_group(drone, music));

	CHECK_NOTHROW(resources.set_group_volume(music, 0.5f));
	CHECK_NOTHROW(bank->play_wave(ping, 0.5f));
	CHECK_NOTHROW(bank->play_effect(drone, true, 0.5f));
	CHECK_NOTHROW(resources.set_group_volume(music, 0.25f));
	bank->pause_effect(drone);
	CHECK_NOTHROW(resources.set_group_volume(music, 1.0f));
	CHECK(bank->effect_state(drone) == SoundState::paused);
	bank->resume_effect(drone);
	CHECK(bank->effect_state(drone) == SoundState::playing);
}

TEST_CASE("devices are independent, and survive a move")
{
	AudioDevice first;
	AudioDevice second;
	const AudioDevice::WaveBankHandle bank = first.open_wave_bank(
		"./content/", "tones", tone_names);
	const AudioDevice::VoiceHandle voice = first.create_voice(bank, 2);
	first.play_voice(voice, true, 1.0f, 0.0f, 0.0f);

	// The second device has no banks of its own: the first one's handle
	// indexes nothing there.
	CHECK_THROWS_AS(second.wave_index(bank, "drone"), std::out_of_range);

	AudioDevice moved(std::move(first));
	CHECK(moved.voice_state(voice) == SoundState::playing);
	CHECK(moved.is_voice_looping(voice));

	moved.suspend();
	moved.resume();
	moved.update();
	CHECK(moved.voice_state(voice) == SoundState::playing);
}

TEST_CASE("sound is unlocked by key, mouse, pointer and touch events and no other")
{
	// What audio_device.h tells a caller about a pad rests on this list: a
	// gamepad has no event among them, and the backend listens for nothing
	// else. Changing the list changes that paragraph.
	const FakeWebAudio fake;
	{
		const AudioDevice device;
		for (int gesture = 0; gesture < 5; gesture++)
		{
			CAPTURE(gesture);
			CHECK(test_listener_count(gesture) == 1);
		}
		CHECK(test_listener_count(5) == 0);
	}

	// And a device that has gone leaves none behind.
	for (int gesture = 0; gesture < 6; gesture++)
	{
		CAPTURE(gesture);
		CHECK(test_listener_count(gesture) == 0);
	}
}

TEST_CASE("a wave's loop region reaches its source node, in seconds")
{
	const FakeWebAudio fake;
	AudioDevice device;
	const AudioDevice::WaveBankHandle bank = device.open_wave_bank(
		"./content/", "loop_region", loop_names);
	const AudioDevice::VoiceHandle looped = device.create_voice(bank, 0);
	const AudioDevice::VoiceHandle whole = device.create_voice(bank, 1);
	const AudioDevice::VoiceHandle once = device.create_voice(bank, 0);

	// Asked for before the gesture, so nothing is built yet, and Escape is
	// not the gesture.
	device.play_voice(looped, true, 1.0f, 0.0f, 0.0f);
	device.play_voice(whole, true, 1.0f, 0.0f, 0.0f);
	device.play_voice(once, false, 1.0f, 0.0f, 0.0f);
	CHECK(test_source_count() == 0);
	test_send_key(1);
	CHECK(test_source_count() == 0);

	// The waiting voices start inside the gesture, in the order they were
	// created.
	test_send_key(0);
	REQUIRE(test_source_count() == 3);

	// Frames 1,000 to 3,000 at 8,000 Hz. The voice starts at the wave's
	// beginning, so what comes before the region plays once.
	CHECK(test_source_value(0, source_loop) == 1.0);
	CHECK(test_source_value(0, source_loop_start) == doctest::Approx(0.125));
	CHECK(test_source_value(0, source_loop_end) == doctest::Approx(0.375));
	CHECK(test_source_value(0, source_offset) == doctest::Approx(0.0));

	// No region: both ends are zero, which Web Audio reads as the whole
	// buffer.
	CHECK(test_source_value(1, source_loop) == 1.0);
	CHECK(test_source_value(1, source_loop_start) == 0.0);
	CHECK(test_source_value(1, source_loop_end) == 0.0);

	// The region loops nothing unless the voice was asked to loop, and a
	// one-shot never is.
	CHECK(test_source_value(2, source_loop) == 0.0);
	device.play_wave(bank, 0, 1.0f, 0.0f, 0.0f);
	REQUIRE(test_source_count() == 4);
	CHECK(test_source_value(3, source_loop) == 0.0);
}

TEST_CASE("a paused looping voice resumes from inside its loop region")
{
	const FakeWebAudio fake;
	AudioDevice device;
	const AudioDevice::WaveBankHandle bank = device.open_wave_bank(
		"./content/", "loop_region", loop_names);
	const AudioDevice::VoiceHandle voice = device.create_voice(bank, 0);
	test_send_key(0);

	device.play_voice(voice, true, 1.0f, 0.0f, 0.0f);
	REQUIRE(test_source_count() == 1);

	// Half a second in, the voice has played the 0.125 s before the region,
	// the 0.25 s region once and 0.125 s of it again.
	test_advance_clock(0.5);
	device.pause_voice(voice);
	device.resume_voice(voice);
	REQUIRE(test_source_count() == 2);
	CHECK(test_source_value(1, source_offset) == doctest::Approx(0.25));
	CHECK(test_source_value(1, source_loop) == 1.0);
	CHECK(test_source_value(1, source_loop_start) == doctest::Approx(0.125));
	CHECK(test_source_value(1, source_loop_end) == doctest::Approx(0.375));

	// Short of the region's end nothing is folded.
	test_advance_clock(0.0625);
	device.pause_voice(voice);
	device.resume_voice(voice);
	REQUIRE(test_source_count() == 3);
	CHECK(test_source_value(2, source_offset) == doctest::Approx(0.3125));

	// An octave up the wave runs at twice the clock: 0.0625 s is 0.125 s of
	// wave, which passes the region's end by 0.0625 s.
	device.set_voice_pitch(voice, 1.0f);
	test_advance_clock(0.0625);
	device.pause_voice(voice);
	device.resume_voice(voice);
	REQUIRE(test_source_count() == 4);
	CHECK(test_source_value(3, source_offset) == doctest::Approx(0.1875));
	CHECK(test_source_value(3, source_rate) == doctest::Approx(2.0));

	// A stop that is not immediate leaves the loop: the node stops looping
	// where it is, and the position runs on past the region's end towards
	// the wave's.
	device.stop_voice(voice, false);
	CHECK(test_source_value(3, source_loop) == 0.0);
	CHECK_FALSE(device.is_voice_looping(voice));
	test_advance_clock(0.125);
	device.pause_voice(voice);
	device.resume_voice(voice);
	REQUIRE(test_source_count() == 5);
	CHECK(test_source_value(4, source_offset) == doctest::Approx(0.4375));
	CHECK(test_source_value(4, source_loop) == 0.0);
}

TEST_CASE("a NaN level is refused before it reaches a node")
{
	// A NaN assigned to an AudioParam throws a TypeError inside the frame,
	// where nothing can answer it. SoundBank and AudioResources refuse one
	// with std::invalid_argument at the call, so the stand-in sees none.
	const FakeWebAudio fake;
	AudioDevice device;
	SoundBankDefinition definition;
	definition.source_path = "tones.json";
	definition.waves = tone_names;
	definition.effects = {
		SoundBankDefinition::Effect{ "drone_loop", "drone" }
	};
	const AudioDevice::WaveBankHandle wave_bank = device.open_wave_bank(
		"./content/", "tones", definition.waves);

	AudioResources resources;
	resources.add_sound_bank("tones",
		build_sound_bank(&device, wave_bank, definition));
	SoundBank* bank = resources.sound_bank("tones");
	const AudioResources::SoundGroupHandle music =
		resources.add_sound_group("music");
	const SoundBank::WaveHandle ping = bank->resolve_wave("ping");
	const SoundBank::EffectHandle drone = bank->resolve_effect("drone_loop");
	bank->set_effect_group(drone, music);
	test_send_key(0);

	bank->play_effect(drone, true, 0.5f);
	REQUIRE(test_source_count() == 1);

	const float not_a_number = std::numeric_limits<float>::quiet_NaN();
	CHECK_THROWS_AS(bank->play_wave(ping, not_a_number), std::invalid_argument);
	CHECK_THROWS_AS(bank->play_wave(ping, 1.0f, not_a_number),
		std::invalid_argument);
	CHECK_THROWS_AS(bank->play_wave(ping, 1.0f, 0.0f, not_a_number),
		std::invalid_argument);
	CHECK_THROWS_AS(bank->set_effect_volume(drone, not_a_number),
		std::invalid_argument);
	CHECK_THROWS_AS(bank->set_effect_pitch(drone, not_a_number),
		std::invalid_argument);
	CHECK_THROWS_AS(bank->set_effect_pan(drone, not_a_number),
		std::invalid_argument);
	CHECK_THROWS_AS(resources.set_group_volume(music, not_a_number),
		std::invalid_argument);

	// No one-shot was built, and the playing voice kept its level.
	CHECK(test_source_count() == 1);
	CHECK(test_gain_value(0) == doctest::Approx(0.5));
	CHECK(test_non_finite_levels() == 0);

	// A level that is in range still arrives.
	resources.set_group_volume(music, 0.5f);
	CHECK(test_gain_value(0) == doctest::Approx(0.25));
	CHECK(test_non_finite_levels() == 0);
}

TEST_CASE("a looping voice with no region wraps at the end of its wave")
{
	const FakeWebAudio fake;
	AudioDevice device;
	const AudioDevice::WaveBankHandle bank = device.open_wave_bank(
		"./content/", "loop_region", loop_names);
	const AudioDevice::VoiceHandle voice = device.create_voice(bank, 1);
	test_send_key(0);

	// A quarter-second wave, once round and half of it again.
	device.play_voice(voice, true, 1.0f, 0.0f, 0.0f);
	test_advance_clock(0.375);
	device.pause_voice(voice);
	device.resume_voice(voice);
	REQUIRE(test_source_count() == 2);
	CHECK(test_source_value(1, source_offset) == doctest::Approx(0.125));
	CHECK(test_source_value(1, source_loop_start) == 0.0);
	CHECK(test_source_value(1, source_loop_end) == 0.0);
}

TEST_CASE("an owned memory bank retains actual PCM, order, levels and lifecycle after caller release")
{
	const FakeWebAudio fake;
	AudioDevice device;
	WaveBankData caller = memory_bank_data();
	const AudioDevice::WaveBankHandle handle = device.open_memory_bank(caller);
	caller = {};
	CHECK(device.wave_index(handle, "looped") == 0);
	CHECK(device.wave_index(handle, "whole") == 1);
	CHECK(device.wave_index(handle, "missing") == -1);

	SoundBankDefinition definition;
	definition.source_path = "generated_pcm";
	definition.waves = { "looped", "whole" };
	definition.effects = { { "loop", "looped" } };
	AudioResources resources;
	resources.add_sound_bank("generated_pcm", build_sound_bank(&device, handle, definition));
	SoundBank* bank = resources.sound_bank("generated_pcm");
	const SoundBank::EffectHandle loop = bank->resolve_effect("loop");
	const SoundBank::WaveHandle whole = bank->resolve_wave("whole");
	const AudioResources::SoundGroupHandle group = resources.add_sound_group("memory_group");
	bank->set_effect_group(loop, group);
	bank->set_wave_group(whole, group);
	resources.set_group_volume(group, 0.5f);
	bank->play_wave(whole);
	bank->play_effect(loop, true, 0.6f, 0.0f, 0.25f);
	CHECK(bank->effect_state(loop) == SoundState::playing);
	CHECK(test_source_count() == 0);
	test_send_key(0);
	REQUIRE(test_source_count() == 1);
	CHECK(test_source_sample(0, 0, 0) == -1.0);
	CHECK(test_source_sample(0, 0, 1) == -0.5);
	CHECK(test_source_sample(0, 0, 2) == 0.0);
	CHECK(test_source_sample(0, 0, 3) == 0.5);
	CHECK(test_source_sample(0, 1, 0) == doctest::Approx(32767.0 / 32768.0));
	CHECK(test_source_sample(0, 1, 1) == 0.5);
	CHECK(test_source_sample(0, 1, 2) == 0.25);
	CHECK(test_source_sample(0, 1, 3) == -0.25);
	CHECK(test_source_value(0, source_loop_start) == doctest::Approx(1.0 / 8000.0));
	CHECK(test_source_value(0, source_loop_end) == doctest::Approx(3.0 / 8000.0));
	CHECK(test_gain_value(0) == doctest::Approx(0.3));
	CHECK(test_pan_value(0) == doctest::Approx(0.25));

	bank->play_wave(whole, 0.8f, 1.0f, -0.5f);
	REQUIRE(test_source_count() == 2);
	CHECK(test_source_sample(1, 0, 0) == -0.25);
	CHECK(test_source_sample(1, 0, 1) == 0.25);
	CHECK(test_source_value(1, source_rate) == 2.0);
	CHECK(test_gain_value(1) == doctest::Approx(0.4));
	CHECK(test_pan_value(1) == -0.5);
	resources.set_group_volume(group, 0.25f);
	CHECK(test_gain_value(0) == doctest::Approx(0.15));
	CHECK(test_gain_value(1) == doctest::Approx(0.4));

	test_advance_clock(4.0 / 8000.0);
	bank->pause_effect(loop);
	CHECK(bank->effect_state(loop) == SoundState::paused);
	CHECK(test_source_stopped(0) == 1);
	bank->set_effect_pitch(loop, 1.0f);
	bank->set_effect_pan(loop, -0.75f);
	bank->resume_effect(loop);
	REQUIRE(test_source_count() == 3);
	CHECK(test_source_value(2, source_offset) == doctest::Approx(2.0 / 8000.0));
	CHECK(test_source_value(2, source_rate) == 2.0);
	CHECK(test_pan_value(2) == -0.75);
	bank->stop_effect(loop, true);
	CHECK(bank->effect_state(loop) == SoundState::stopped);
	CHECK(test_source_stopped(2) == 1);
	device.suspend();
	bank->play_wave(whole);
	CHECK(test_source_count() == 3);
	device.resume();
	CHECK(test_source_count() == 3);
	CHECK(test_non_finite_levels() == 0);
}

TEST_CASE("a refused memory bank publishes neither its first wave nor its bank index")
{
	const FakeWebAudio fake;
	AudioDevice device;
	WaveBankData invalid = memory_bank_data();
	invalid.waves[0].channels = 3;
	CHECK_THROWS_AS(device.open_memory_bank(invalid), std::invalid_argument);
	CHECK(test_buffer_count() == 0);
	const WaveBankData data = memory_bank_data();
	test_refuse_buffer_after(1);
	try
	{
		device.open_memory_bank(data);
		FAIL("the recording AudioBuffer refusal was accepted");
	}
	catch (const std::runtime_error& error)
	{
		const std::string message = error.what();
		CHECK(message.find("generated_pcm") != std::string::npos);
		CHECK(message.find("whole") != std::string::npos);
		CHECK(message.find("recording AudioBuffer refused") != std::string::npos);
	}
	const AudioDevice::WaveBankHandle handle = device.open_memory_bank(data);
	CHECK(handle.index() == 0);
	CHECK(device.wave_index(handle, "looped") == 0);
	CHECK(device.wave_index(handle, "whole") == 1);
	const AudioDevice::VoiceHandle voice = device.create_voice(handle, 1);
	device.play_voice(voice, true, 1.0f, 0.0f, 0.0f);
	test_send_key(0);
	REQUIRE(test_source_count() == 1);
	CHECK(test_source_sample(0, 0, 0) == -0.25);
	CHECK(test_source_value(0, source_loop_start) == 0.0);
	CHECK(test_source_value(0, source_loop_end) == 0.0);
}

TEST_CASE("Web Audio bridge counts are checked before signed narrowing without large buffers")
{
	const size_t limit = static_cast<size_t>(std::numeric_limits<int>::max());
	const uint32_t loop_limit = static_cast<uint32_t>(limit);
	CHECK_NOTHROW(detail::check_web_audio_wave_counts(limit, loop_limit - 1, 1, "bank", "wave"));
	CHECK_NOTHROW(detail::check_web_audio_wave_counts(4, std::numeric_limits<uint32_t>::max(), 0, "bank", "wave"));
	CHECK_THROWS_AS(detail::check_web_audio_wave_counts(limit + 1, 0, 0, "bank", "wave"), std::runtime_error);
	CHECK_THROWS_AS(detail::check_web_audio_wave_counts(limit, loop_limit + 1, 1, "bank", "wave"), std::runtime_error);
	CHECK_THROWS_AS(detail::check_web_audio_wave_counts(limit, 0, loop_limit + 1, "bank", "wave"), std::runtime_error);
}

TEST_CASE("Web Audio music stream unlocks without any sound bank and schedules stereo chunks on update")
{
	const FakeWebAudio fake;
	AudioDevice device;

	// Stream-only device: no banks opened at all.
	const AudioDevice::StreamHandle music =
		device.open_music_stream("./content/tone.ogg");
	CHECK(device.stream_state(music) == SoundState::stopped);

	// Playing before gesture records playing state without creating nodes yet.
	device.play_stream(music, true, 0.5f);
	CHECK(device.stream_state(music) == SoundState::playing);
	CHECK(device.is_stream_looping(music));
	CHECK(test_source_count() == 0);

	// First user gesture unlocks AudioContext even with zero sound banks.
	test_send_key(0);
	device.update();
	REQUIRE(test_source_count() >= 1);
	CHECK(test_gain_value(0) == doctest::Approx(0.5));
	CHECK(test_non_finite_levels() == 0);

	device.set_stream_volume(music, 0.25f);
	CHECK(test_gain_value(0) == doctest::Approx(0.25));

	device.pause_stream(music);
	CHECK(device.stream_state(music) == SoundState::paused);
	CHECK(test_source_stopped(0) == 1);

	device.resume_stream(music);
	CHECK(device.stream_state(music) == SoundState::playing);
	CHECK(test_source_count() >= 2);

	device.stop_stream(music);
	CHECK(device.stream_state(music) == SoundState::stopped);
	CHECK_FALSE(device.is_stream_looping(music));
	CHECK(test_non_finite_levels() == 0);
}

TEST_CASE("Web Audio non-looping music stream reaches stopped at EOF and supports pause/resume")
{
	const FakeWebAudio fake;
	AudioDevice device;
	const AudioDevice::StreamHandle music =
		device.open_music_stream("./content/tone.ogg");
	device.play_stream(music, false, 0.75f);
	CHECK(device.stream_state(music) == SoundState::playing);
	CHECK_FALSE(device.is_stream_looping(music));
	test_send_key(0);
	for (int tick = 0; tick < 64 && device.stream_state(music) == SoundState::playing; ++tick)
	{
		device.update();
	}
	device.pause_stream(music);
	device.resume_stream(music);
	device.stop_stream(music);
	CHECK(device.stream_state(music) == SoundState::stopped);
	CHECK(test_non_finite_levels() == 0);
}
