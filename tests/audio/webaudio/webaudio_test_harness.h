#pragma once

#include "engine/assets/sound_bank_loader.h"
#include "engine/audio/audio_device.h"
#include "engine/audio/audio_resources.h"
#include "engine/audio/sound_bank.h"
#include "engine/audio/wave_data.h"

#include <limits>
#include <memory>
#include <string>
#include <vector>

extern "C"
{
	void test_install_fake_web_audio();
	void test_remove_fake_web_audio();
	void test_send_key(int escape);
	void test_advance_clock(double seconds);
	void test_finish_ended_sources();
	void test_set_nan_buffer_duration(int enabled);
	int test_source_count();
	double test_source_value(int source, int which);
	int test_non_finite_levels();
	double test_gain_value(int gain);
	double test_pan_value(int panner);
	double test_source_sample(int source, int channel, int frame);
	int test_source_stopped(int source);
	void test_refuse_buffer_after(int count);
	int test_buffer_count();
	int test_listener_count(int which);
}

namespace webaudio_tests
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
		labrador::AudioDevice device;
		labrador::AudioDevice::WaveBankHandle wave_bank;
		std::unique_ptr<labrador::SoundBank> bank;

		Fixture()
		{
			labrador::SoundBankDefinition definition;
			definition.source_path = "tones.json";
			definition.waves = tone_names;
			definition.effects = {
				labrador::SoundBankDefinition::Effect{ "drone_loop", "drone" },
				labrador::SoundBankDefinition::Effect{ "ping_once", "ping" }
			};

			this->wave_bank = this->device.open_wave_bank("./content/",
				"tones", definition.waves);
			this->bank = labrador::build_sound_bank(&this->device, this->wave_bank,
				definition);
		}
	};

	inline labrador::WaveBankData memory_bank_data()
	{
		labrador::WaveData looped;
		looped.name = "looped";
		looped.channels = 2;
		looped.sample_rate = 8000;
		looped.loop_start = 1;
		looped.loop_length = 2;
		looped.samples = { -32768, 32767, -16384, 16384, 0, 8192, 16384, -8192 };
		labrador::WaveData whole;
		whole.name = "whole";
		whole.channels = 1;
		whole.sample_rate = 8000;
		whole.loop_start = std::numeric_limits<uint32_t>::max();
		whole.samples = { -8192, 8192 };
		labrador::WaveBankData data;
		data.name = "generated_pcm";
		data.waves.push_back(std::move(looped));
		data.waves.push_back(std::move(whole));
		return data;
	}
}
