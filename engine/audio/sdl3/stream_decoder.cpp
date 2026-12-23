#include "engine/audio/sdl3/stream_decoder.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace labrador::detail
{
	std::size_t StreamDecoder::carry_frames() const noexcept
	{
		return this->source_carry.size() / 2u;
	}

	void StreamDecoder::initialize(OggVorbisStream stream, int ring_frames)
	{
		this->source_rate = stream.sample_rate();
		this->decoder = std::move(stream);
		this->reset_stream_state();
		this->ensure_scratch();
		if (ring_frames > 0)
		{
			this->output_scratch.reserve(
				static_cast<std::size_t>(ring_frames) * 2u);
		}
		if (this->source_rate != mixer_sample_rate)
		{
			this->source_carry.reserve(
				static_cast<std::size_t>(chunk_frames) * 4u);
		}
	}

	void StreamDecoder::ensure_scratch()
	{
		const std::size_t required = static_cast<std::size_t>(chunk_frames) * 2u;
		if (this->decoded_scratch.size() < required)
		{
			this->decoded_scratch.resize(required, 0.0f);
		}
	}

	void StreamDecoder::reset_stream_state() noexcept
	{
		this->resample_phase = 0.0;
		this->eof_reached = false;
		this->source_eof = false;
		this->source_carry.clear();
	}

	void StreamDecoder::release() noexcept
	{
		this->decoder = OggVorbisStream();
		this->reset_stream_state();
		this->source_carry.shrink_to_fit();
		this->decoded_scratch.clear();
		this->decoded_scratch.shrink_to_fit();
		this->output_scratch.clear();
		this->output_scratch.shrink_to_fit();
	}

	void StreamDecoder::refill_source_carry(bool looping)
	{
		this->ensure_scratch();
		while (this->carry_frames() < static_cast<std::size_t>(chunk_frames) &&
			!this->source_eof)
		{
			const int want = chunk_frames -
				static_cast<int>(this->carry_frames());
			const int got = this->decoder.read_looping_stereo_float(
				this->decoded_scratch.data(), want, looping);
			if (got == 0)
			{
				this->source_eof = true;
				break;
			}
			this->source_carry.insert(this->source_carry.end(),
				this->decoded_scratch.begin(),
				this->decoded_scratch.begin() +
					static_cast<std::ptrdiff_t>(got) * 2);
		}
	}

	int StreamDecoder::decode_frames(int writable, bool looping)
	{
		this->ensure_scratch();
		this->output_scratch.clear();
		int produced = 0;
		const double ratio = static_cast<double>(this->source_rate) /
			static_cast<double>(mixer_sample_rate);

		if (this->source_rate == mixer_sample_rate)
		{
			while (produced < writable && !this->eof_reached)
			{
				const int want_out =
					std::min(writable - produced, chunk_frames);
				const int got = this->decoder.read_looping_stereo_float(
					this->decoded_scratch.data(), want_out, looping);
				if (got == 0)
				{
					this->eof_reached = true;
					break;
				}
				this->output_scratch.insert(this->output_scratch.end(),
					this->decoded_scratch.begin(),
					this->decoded_scratch.begin() +
						static_cast<std::ptrdiff_t>(got) * 2);
				produced += got;
			}
		}
		else
		{
			while (produced < writable && !this->eof_reached)
			{
				this->refill_source_carry(looping);
				const std::size_t available = this->carry_frames();
				if (available == 0)
				{
					this->eof_reached = true;
					break;
				}

				double position = this->resample_phase;
				// Stop one frame before the end while more source remains
				// so interpolation always has a genuine lookahead sample.
				const double limit = this->source_eof
					? static_cast<double>(available)
					: static_cast<double>(available > 1u ? available - 1u : 0u);
				while (produced < writable && position < limit)
				{
					const std::size_t frame0 = static_cast<std::size_t>(position);
					const std::size_t frame1 = std::min(frame0 + 1u, available - 1u);
					const float fraction =
						static_cast<float>(position - static_cast<double>(frame0));
					const std::size_t offset0 = frame0 * 2u;
					const std::size_t offset1 = frame1 * 2u;
					const float left = this->source_carry[offset0] +
						(this->source_carry[offset1] - this->source_carry[offset0]) * fraction;
					const float right = this->source_carry[offset0 + 1u] +
						(this->source_carry[offset1 + 1u] - this->source_carry[offset0 + 1u]) * fraction;
					this->output_scratch.push_back(left);
					this->output_scratch.push_back(right);
					produced++;
					position += ratio;
				}

				const std::size_t consumed = std::min(
					available, static_cast<std::size_t>(position));
				if (consumed > 0)
				{
					this->source_carry.erase(
						this->source_carry.begin(),
						this->source_carry.begin() +
							static_cast<std::ptrdiff_t>(consumed) * 2);
					position -= static_cast<double>(consumed);
				}
				this->resample_phase = position;

				if (this->source_eof && this->carry_frames() == 0)
				{
					this->eof_reached = true;
					break;
				}
			}
		}

		return produced;
	}
}
