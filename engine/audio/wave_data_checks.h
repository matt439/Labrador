#pragma once

#include "engine/audio/wave_data.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>

namespace labrador::detail
{
	// Portable PCM size ceiling (2 GiB), keeping allocations bounded across backends.
	inline constexpr size_t max_pcm_bytes = 0x80000000u;

	constexpr bool portable_pcm_size_fits(size_t samples, size_t frames) noexcept
	{
		return samples <= max_pcm_bytes / sizeof(int16_t) &&
			frames <= static_cast<size_t>(std::numeric_limits<int>::max());
	}

	// Refuses NaN before clamping so no backend receives an unrepresentable level.
	inline float clamp_audio_level(float value, float minimum, float maximum,
		const char* call, const char* level)
	{
		if (std::isnan(value))
		{
			throw std::invalid_argument(std::string(call) + ": the " + level +
				" is NaN.");
		}
		return std::clamp(value, minimum, maximum);
	}

	// Load-time checks shared by the memory-bank backends. This does not
	// publish data, mutate the bank or depend on an audio API.
	// Throws std::invalid_argument with bank/wave context; bad_alloc propagates.
	void validate_wave_bank_data(const WaveBankData& bank);
}
