#pragma once

#include <string>

namespace labrador::detail
{
	// Streaming Ogg Vorbis file decoder behind the SDL3, Web Audio and null
	// audio backends. Opens the file via UTF-8 path conversion and decodes
	// incremental stereo float PCM frames without loading whole tracks into
	// memory.
	class OggVorbisStream
	{
	public:
		OggVorbisStream() noexcept = default;
		~OggVorbisStream();

		OggVorbisStream(OggVorbisStream&& other) noexcept;
		OggVorbisStream& operator=(OggVorbisStream&& other) noexcept;

		OggVorbisStream(const OggVorbisStream&) = delete;
		OggVorbisStream& operator=(const OggVorbisStream&) = delete;

		// Opens the Ogg Vorbis file at UTF-8 `path`.
		// Throws std::out_of_range naming `path` if the file does not exist,
		// and std::runtime_error naming `path` if it cannot be opened, decoded,
		// or has unsupported channel count (not 1 or 2) or sample rate (outside
		// 8000..96000 Hz).
		static OggVorbisStream open_file(const std::string& path);

		bool is_open() const noexcept { return this->decoder_ != nullptr; }
		int channels() const noexcept { return this->channels_; }
		int sample_rate() const noexcept { return this->sample_rate_; }

		// Rewinds to the beginning of the stream. Returns false if seeking fails.
		bool rewind();

		// Decodes up to `max_frames` stereo float frames (interleaved L, R)
		// into `out_stereo` (which must hold at least max_frames * 2 floats).
		// Mono sources are automatically duplicated to stereo. Returns the
		// number of frames decoded, or 0 at end of stream or decode error
		// (see last_error()). Throws std::bad_alloc on VORBIS_outofmem.
		int read_interleaved_stereo_float(float* out_stereo, int max_frames);

		// Like read_interleaved_stereo_float(), but when `looping` is true and
		// the stream reaches a clean EOF (last_error() == 0), rewinds once and
		// retries. A mid-stream decode error leaves last_error() intact and
		// returns 0 without rewinding.
		int read_looping_stereo_float(float* out_stereo, int max_frames,
			bool looping);

		// Last stb_vorbis error code observed when decoding returned 0 frames
		// (0 means clean EOF or no error).
		int last_error() const noexcept { return this->last_error_; }

	private:
		explicit OggVorbisStream(void* decoder, void* file, int channels,
			int sample_rate) noexcept;
		void close() noexcept;

		void* decoder_ = nullptr;
		void* file_ = nullptr;
		int channels_ = 0;
		int sample_rate_ = 0;
		int last_error_ = 0;
	};
}
