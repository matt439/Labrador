#include "engine/audio/ogg_vorbis_stream.h"

#include "engine/core/file_path.h"

#define STB_VORBIS_HEADER_ONLY
#include <stb_vorbis.c>

#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <string>

namespace labrador::detail
{
	namespace
	{
		FILE* open_binary_file(const std::string& utf8_path)
		{
			const std::filesystem::path native = path_from_utf8(utf8_path);
#ifdef _WIN32
			FILE* file = nullptr;
			if (_wfopen_s(&file, native.c_str(), L"rb") != 0)
			{
				return nullptr;
			}
			return file;
#else
			return std::fopen(native.c_str(), "rb");
#endif
		}
	}

	OggVorbisStream::OggVorbisStream(void* decoder, void* file, int channels,
		int sample_rate) noexcept :
		decoder_(decoder),
		file_(file),
		channels_(channels),
		sample_rate_(sample_rate)
	{
	}

	OggVorbisStream::~OggVorbisStream()
	{
		this->close();
	}

	OggVorbisStream::OggVorbisStream(OggVorbisStream&& other) noexcept :
		decoder_(other.decoder_),
		file_(other.file_),
		channels_(other.channels_),
		sample_rate_(other.sample_rate_)
	{
		other.decoder_ = nullptr;
		other.file_ = nullptr;
		other.channels_ = 0;
		other.sample_rate_ = 0;
	}

	OggVorbisStream& OggVorbisStream::operator=(
		OggVorbisStream&& other) noexcept
	{
		if (this != &other)
		{
			this->close();
			this->decoder_ = other.decoder_;
			this->file_ = other.file_;
			this->channels_ = other.channels_;
			this->sample_rate_ = other.sample_rate_;
			other.decoder_ = nullptr;
			other.file_ = nullptr;
			other.channels_ = 0;
			other.sample_rate_ = 0;
		}
		return *this;
	}

	void OggVorbisStream::close() noexcept
	{
		if (this->decoder_ != nullptr)
		{
			stb_vorbis_close(static_cast<stb_vorbis*>(this->decoder_));
			this->decoder_ = nullptr;
		}
		if (this->file_ != nullptr)
		{
			std::fclose(static_cast<FILE*>(this->file_));
			this->file_ = nullptr;
		}
		this->channels_ = 0;
		this->sample_rate_ = 0;
	}

	OggVorbisStream OggVorbisStream::open_file(const std::string& path)
	{
		const std::filesystem::path native = path_from_utf8(path);
		if (!std::filesystem::exists(native))
		{
			throw std::out_of_range("No Ogg Vorbis file at " + path + ".");
		}

		FILE* file = open_binary_file(path);
		if (file == nullptr)
		{
			throw std::runtime_error(
				"Could not open Ogg Vorbis file " + path + ".");
		}

		int error = VORBIS__no_error;
		stb_vorbis* decoder = stb_vorbis_open_file(file, 0, &error, nullptr);
		if (decoder == nullptr)
		{
			std::fclose(file);
			throw std::runtime_error(
				"Could not decode Ogg Vorbis file '" + path +
				"' (stb_vorbis error " + std::to_string(error) + ").");
		}

		const stb_vorbis_info info = stb_vorbis_get_info(decoder);
		if (info.channels < 1 || info.channels > 2)
		{
			stb_vorbis_close(decoder);
			std::fclose(file);
			throw std::runtime_error(
				"Ogg Vorbis file '" + path + "' has " +
				std::to_string(info.channels) +
				" channels; only mono (1) and stereo (2) are supported.");
		}
		if (info.sample_rate < 8000u || info.sample_rate > 96000u)
		{
			stb_vorbis_close(decoder);
			std::fclose(file);
			throw std::runtime_error(
				"Ogg Vorbis file '" + path + "' has sample rate " +
				std::to_string(info.sample_rate) +
				" Hz; supported range is 8000..96000 Hz.");
		}

		return OggVorbisStream(decoder, file, info.channels,
			static_cast<int>(info.sample_rate));
	}

	void OggVorbisStream::rewind()
	{
		if (this->decoder_ != nullptr)
		{
			static_cast<void>(stb_vorbis_seek_start(
				static_cast<stb_vorbis*>(this->decoder_)));
		}
	}

	void OggVorbisStream::seek_frame(unsigned int frame)
	{
		if (this->decoder_ != nullptr)
		{
			static_cast<void>(stb_vorbis_seek_frame(
				static_cast<stb_vorbis*>(this->decoder_), frame));
		}
	}

	int OggVorbisStream::read_interleaved_stereo_float(float* out_stereo,
		int max_frames)
	{
		if (this->decoder_ == nullptr || out_stereo == nullptr ||
			max_frames <= 0)
		{
			return 0;
		}
		return stb_vorbis_get_samples_float_interleaved(
			static_cast<stb_vorbis*>(this->decoder_), 2, out_stereo,
			max_frames * 2);
	}
}
