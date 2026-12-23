#pragma once

#include "engine/audio/ogg_vorbis_stream.h"
#include "engine/audio/sdl3/mixer.h"

#include <cstddef>
#include <vector>

namespace labrador::detail
{
	// Per-stream Ogg Vorbis decode and linear resampling state owned by the
	// control thread; no SDL3 or mutex dependency.
	struct StreamDecoder
	{
		static constexpr int chunk_frames = 2048;

		OggVorbisStream decoder;
		int source_rate = mixer_sample_rate;
		double resample_phase = 0.0;
		bool eof_reached = false;
		bool source_eof = false;
		bool closed = false;
		std::vector<float> source_carry;
		std::vector<float> decoded_scratch;
		std::vector<float> output_scratch;

		std::size_t carry_frames() const noexcept;
		void initialize(OggVorbisStream stream, int ring_frames);
		void ensure_scratch();
		void reset_stream_state() noexcept;
		void release() noexcept;
		void refill_source_carry(bool looping);
		int decode_frames(int writable, bool looping);
	};
}
