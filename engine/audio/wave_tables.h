#pragma once

#include "engine/audio/audio_device.h"
#include "engine/audio/wave_data.h"
#include "engine/audio/xwb_file.h"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace labrador::detail
{
	// One voice's state as the seam reports it, shared across every backend so
	// state transitions agree everywhere.
	struct VoiceRecord
	{
		AudioDevice::WaveBankHandle bank;
		int wave = -1;
		SoundState state = SoundState::stopped;
		bool looping = false;
	};

	// The wave-name and voice tables the SDL3, null, and Web Audio backends
	// keep for themselves. Every bounds check throws the seam's
	// std::out_of_range in the same wording so no client can tell the backends
	// apart by how they refuse it.
	//
	// Not a public type: AudioDevice is the game's way in. A header alone,
	// shared across the audio backends without adding a separate engine
	// translation unit.
	class WaveTables
	{
	public:
		// Reserve before another backend-owned table publishes its bank. The
		// subsequent add_bank(std::move(names)) then needs no allocation.
		void reserve_bank()
		{
			if (this->banks_.size() >= static_cast<size_t>(std::numeric_limits<int>::max()))
			{
				throw std::length_error("Audio bank table exceeds the handle index range.");
			}
			this->banks_.reserve(this->banks_.size() + 1);
			this->bank_closed_.reserve(this->bank_closed_.size() + 1);
		}

		// Keeps a bank's wave names, in the order whose index wave_index
		// answers with.
		AudioDevice::WaveBankHandle add_bank(std::vector<std::string> names)
		{
			this->banks_.push_back(std::move(names));
			this->bank_closed_.push_back(false);
			return AudioDevice::WaveBankHandle(
				static_cast<int>(this->banks_.size()) - 1);
		}

		// Marks `bank` closed and closes every voice that references it.
		// Returns false if the valid handle was already closed.
		bool close_bank(AudioDevice::WaveBankHandle bank)
		{
			const size_t index = static_cast<size_t>(bank.index());
			if (!bank.valid() || index >= this->banks_.size())
			{
				throw std::out_of_range(
					"A wave bank was reached through an unresolved handle.");
			}
			if (this->bank_closed_[index])
			{
				return false;
			}
			this->bank_closed_[index] = true;
			this->banks_[index].clear();
			this->banks_[index].shrink_to_fit();
			for (size_t i = 0; i < this->voices_.size(); ++i)
			{
				if (!this->voice_closed_[i] && this->voices_[i].bank == bank)
				{
					this->voices_[i].state = SoundState::stopped;
					this->voices_[i].looping = false;
					this->voice_closed_[i] = true;
				}
			}
			return true;
		}

		// The index of `wave_name` in the bank, or -1 for a name the bank
		// does not have.
		int wave_index(AudioDevice::WaveBankHandle bank,
			const std::string& wave_name) const
		{
			const std::vector<std::string>& names = this->bank(bank);
			const std::vector<std::string>::const_iterator found =
				std::find(names.begin(), names.end(), wave_name);
			return found == names.end()
				? -1
				: static_cast<int>(found - names.begin());
		}

		// The number of waves held by `bank`.
		int wave_count(AudioDevice::WaveBankHandle bank) const
		{
			return static_cast<int>(this->bank(bank).size());
		}

		// Refuses a wave index the bank does not hold, for create_voice.
		void check_voice_wave(AudioDevice::WaveBankHandle bank,
			int wave_index) const
		{
			if (!this->holds(bank, wave_index))
			{
				throw std::out_of_range(
					"A voice was asked for a wave the bank does not hold.");
			}
		}

		// Refuses a wave index the bank does not hold, for play_wave.
		void check_played_wave(AudioDevice::WaveBankHandle bank,
			int wave_index) const
		{
			if (!this->holds(bank, wave_index))
			{
				throw std::out_of_range(
					"A wave was played that the bank does not hold.");
			}
		}

		// Reserve before another backend-owned table publishes its voice. The
		// subsequent add_voice then needs no allocation.
		void reserve_voice()
		{
			if (this->voices_.size() >= static_cast<size_t>(std::numeric_limits<int>::max()))
			{
				throw std::length_error("Audio voice table exceeds the handle index range.");
			}
			this->voices_.reserve(this->voices_.size() + 1);
			this->voice_closed_.reserve(this->voice_closed_.size() + 1);
		}

		// Keeps a voice's state and returns the index it was kept at.
		int add_voice(const VoiceRecord& voice)
		{
			this->voices_.push_back(voice);
			this->voice_closed_.push_back(false);
			return static_cast<int>(this->voices_.size()) - 1;
		}

		// Marks `handle` closed. Returns false if the valid handle was already
		// closed.
		bool close_voice(AudioDevice::VoiceHandle handle)
		{
			const size_t index = static_cast<size_t>(handle.index());
			if (!handle.valid() || index >= this->voices_.size())
			{
				throw std::out_of_range(
					"A voice was reached through an unresolved handle.");
			}
			if (this->voice_closed_[index])
			{
				return false;
			}
			this->voices_[index].state = SoundState::stopped;
			this->voices_[index].looping = false;
			this->voice_closed_[index] = true;
			return true;
		}

		VoiceRecord& voice(AudioDevice::VoiceHandle handle)
		{
			const size_t index = static_cast<size_t>(handle.index());
			if (!handle.valid() || index >= this->voices_.size() ||
				this->voice_closed_[index])
			{
				throw std::out_of_range(
					"A voice was reached through an unresolved handle.");
			}
			return this->voices_[index];
		}

		// A bank's wave names, as add_bank kept them.
		const std::vector<std::string>& bank(
			AudioDevice::WaveBankHandle handle) const
		{
			const size_t index = static_cast<size_t>(handle.index());
			if (!handle.valid() || index >= this->banks_.size() ||
				this->bank_closed_[index])
			{
				throw std::out_of_range(
					"A wave bank was reached through an unresolved handle.");
			}
			return this->banks_[index];
		}

	private:
		std::vector<std::vector<std::string>> banks_;
		std::vector<bool> bank_closed_;
		std::vector<VoiceRecord> voices_;
		std::vector<bool> voice_closed_;

		bool holds(AudioDevice::WaveBankHandle bank, int wave_index) const
		{
			const std::vector<std::string>& names = this->bank(bank);
			return wave_index >= 0 &&
				static_cast<size_t>(wave_index) < names.size();
		}
	};

	// Checks that `handle` indexes into a table of `count` streams.
	// Throws the seam's std::out_of_range wording across every backend.
	inline size_t check_stream_handle(AudioDevice::StreamHandle handle,
		size_t count)
	{
		const size_t index = static_cast<size_t>(handle.index());
		if (!handle.valid() || index >= count)
		{
			throw std::out_of_range(
				"AudioDevice stream handle is out of range.");
		}
		return index;
	}

	inline std::string container_path(const std::string& directory,
		const std::string& name)
	{
		if (directory.empty() || directory.back() == '/' ||
			directory.back() == '\\')
		{
			return directory + name + ".xwb";
		}
		return directory + "/" + name + ".xwb";
	}

	// Opens `<directory><name>.xwb`, translates reader failures uniformly
	// (preserving bad_alloc so out-of-memory never becomes a missing
	// optional bank), and checks that every requested wave name is present.
	inline WaveBankData open_validated_xwb(const std::string& path,
		const std::vector<std::string>& wave_names)
	{
		WaveBankData data;
		try
		{
			data = read_xwb_file(path);
		}
		catch (const std::bad_alloc&)
		{
			throw;
		}
		catch (const std::exception& unread)
		{
			throw std::runtime_error("Failed to open wave bank: " + path +
				" (" + unread.what() + ")");
		}

		for (const std::string& wave_name : wave_names)
		{
			const std::vector<WaveData>::const_iterator found =
				std::find_if(data.waves.begin(), data.waves.end(),
					[&wave_name](const WaveData& wave)
					{
						return wave.name == wave_name;
					});
			if (found == data.waves.end())
			{
				throw std::out_of_range("Wave bank '" + path +
					"' has no wave named '" + wave_name + "'.");
			}
		}

		return data;
	}
}
