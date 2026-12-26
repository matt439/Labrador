#include "engine/assets/sound_bank_loader.h"

#include "engine/assets/json.h"
#include "engine/assets/json_object_keys.h"
#include "engine/audio/audio_device.h"
#include "engine/audio/sound_bank.h"
#include "engine/core/registry.h"

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace labrador
{
	namespace
	{
		bool holds(const std::vector<std::string>& names,
			const std::string& name)
		{
			return std::find(names.begin(), names.end(), name) != names.end();
		}

		bool names_effect(const std::vector<SoundBankDefinition::Effect>& effects,
			const std::string& name)
		{
			for (const SoundBankDefinition::Effect& effect : effects)
			{
				if (effect.name == name)
				{
					return true;
				}
			}
			return false;
		}
	}

	SoundBankDefinition read_sound_bank_definition(const char* json_path)
	{
		const JsonDocument document = read_json_file(json_path);
		const JsonValue root = document.root();
		detail::reject_unknown_keys(root, { "waves",
			"create_effect_instance_for_each_wave", "sound_effect_instances" });

		SoundBankDefinition definition;
		definition.source_path = document.source_path();

		// The declared wave list, in order and without repeats. A registry
		// absorbs a repeat by refilling the name's slot, which is invisible; a
		// list is not a registry, so it is dropped here instead and the result
		// is the same one effect.
		const JsonValue waves = root.array("waves");
		for (size_t index = 0; index < waves.size(); ++index)
		{
			const JsonValue wave_value = waves.at(index);
			const std::string wave = wave_value.as_identifier();
			if (wave.empty())
			{
				throw std::runtime_error(wave_value.where() +
					": wave name must be non-empty.");
			}
			if (!holds(definition.waves, wave))
			{
				definition.waves.push_back(wave);
			}
		}

		if (root.boolean("create_effect_instance_for_each_wave"))
		{
			for (const std::string& wave : definition.waves)
			{
				definition.effects.push_back(
					SoundBankDefinition::Effect{ wave, wave });
			}
		}

		const JsonValue effects = root.array("sound_effect_instances");
		for (size_t index = 0; index < effects.size(); ++index)
		{
			const JsonValue effect = effects.at(index);
			detail::reject_unknown_keys(effect, { "name", "wave" });
			const std::string name = effect.identifier("name");
			if (name.empty())
			{
				throw std::runtime_error(effect.where() +
					": sound effect instance 'name' must be non-empty.");
			}

			// Two definitions claiming one name is a content bug rather than an
			// overwrite, and this is the line that says so. Registry::add refills
			// a name's slot rather than rejecting it, so nothing below here would
			// - and a silent second voice on one name is the same defect whatever
			// holds them.
			if (names_effect(definition.effects, name))
			{
				throw std::runtime_error("'" + definition.source_path +
					"': two sound effect instances are named '" + name + "'");
			}

			const std::string wave = effect.identifier("wave");
			if (wave.empty())
			{
				throw std::runtime_error(effect.where() +
					": sound effect instance 'wave' must be non-empty.");
			}
			definition.effects.push_back(
				SoundBankDefinition::Effect{ name, wave });

			// An effect may name a wave omitted from `waves`. Add it to the
			// union used by a backend without a container for wave_index,
			// preserving first-seen order without duplicate waves.
			if (!holds(definition.waves, wave))
			{
				definition.waves.push_back(wave);
			}
		}

		return definition;
	}

	std::unique_ptr<SoundBank> build_sound_bank(AudioDevice* device,
		AudioDevice::WaveBankHandle wave_bank,
		const SoundBankDefinition& definition)
	{
		if (device == nullptr)
		{
			throw std::invalid_argument(
				"build_sound_bank requires a non-null AudioDevice.");
		}
		// Validate duplicate effect names and resolve all wave indices before
		// allocating any voices so validation failures never strand voices.
		std::vector<int> resolved_waves;
		resolved_waves.reserve(definition.effects.size());
		for (size_t i = 0; i < definition.effects.size(); ++i)
		{
			const SoundBankDefinition::Effect& effect = definition.effects[i];
			for (size_t j = 0; j < i; ++j)
			{
				if (definition.effects[j].name == effect.name)
				{
					throw std::runtime_error("'" + definition.source_path +
						"': duplicate sound effect '" + effect.name + "'");
				}
			}
			const int wave = device->wave_index(wave_bank, effect.wave);
			if (wave < 0)
			{
				// Unreachable through a backend that checked the definition's
				// wave list when it opened the bank, which every backend in this
				// tree does. It is here because "the seam answers -1" is the contract
				// and a caller that ignores it is the defect this class exists
				// to make loud (T6).
				throw std::out_of_range("'" + definition.source_path +
					"': the wave bank has no wave named '" + effect.wave + "'");
			}
			resolved_waves.push_back(wave);
		}

		struct CreatedVoicesGuard
		{
			AudioDevice* device = nullptr;
			std::vector<AudioDevice::VoiceHandle> voices;
			bool active = true;
			~CreatedVoicesGuard() noexcept
			{
				if (this->active)
				{
					for (const AudioDevice::VoiceHandle voice : this->voices)
					{
						try
						{
							this->device->destroy_voice(voice);
						}
						catch (...)
						{
						}
					}
				}
			}
		};
		CreatedVoicesGuard voice_guard{ device, {}, true };
		voice_guard.voices.reserve(definition.effects.size());

		Registry<SoundBank::SoundEffect> effects("SoundEffect");
		for (size_t i = 0; i < definition.effects.size(); ++i)
		{
			const SoundBankDefinition::Effect& effect = definition.effects[i];
			const AudioDevice::VoiceHandle voice =
				device->create_voice(wave_bank, resolved_waves[i]);
			voice_guard.voices.push_back(voice);
			effects.add(effect.name,
				std::make_unique<SoundBank::SoundEffect>(
					SoundBank::SoundEffect{ voice }));
		}

		std::unique_ptr<SoundBank> bank =
			std::make_unique<SoundBank>(device, wave_bank, std::move(effects));
		voice_guard.active = false;
		return bank;
	}
}
