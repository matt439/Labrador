#include "engine/audio/ogg_vorbis_stream.h"

#include "engine/core/file_path.h"

#define STB_VORBIS_HEADER_ONLY
#include <stb_vorbis.c>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>

namespace labrador::detail
{
	namespace
	{
		FILE* open_binary_file(const std::filesystem::path& native)
		{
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
		sample_rate_(other.sample_rate_),
		last_error_(other.last_error_)
	{
		other.decoder_ = nullptr;
		other.file_ = nullptr;
		other.channels_ = 0;
		other.sample_rate_ = 0;
		other.last_error_ = 0;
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
			this->last_error_ = other.last_error_;
			other.decoder_ = nullptr;
			other.file_ = nullptr;
			other.channels_ = 0;
			other.sample_rate_ = 0;
			other.last_error_ = 0;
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
		this->last_error_ = 0;
	}

	OggVorbisStream OggVorbisStream::open_file(const std::string& path)
	{
		const std::filesystem::path native = path_from_utf8(path);

		std::error_code dir_error;
		if (std::filesystem::is_directory(native, dir_error))
		{
			throw std::runtime_error(
				"Ogg Vorbis path '" + path + "' is a directory.");
		}

		FILE* file = open_binary_file(native);
		if (file == nullptr)
		{
			std::error_code exists_error;
			const bool exists = std::filesystem::exists(native, exists_error);
			if (exists || exists_error)
			{
				throw std::runtime_error("Could not open Ogg Vorbis file " +
					path + (exists_error ? ": " + exists_error.message() : "."));
			}
			throw std::out_of_range("No Ogg Vorbis file at " + path + ".");
		}

		std::error_code size_error;
		const std::uintmax_t file_size =
			std::filesystem::file_size(native, size_error);
		const std::uintmax_t max_stb_size = static_cast<std::uintmax_t>(
			std::min<long long>(
				static_cast<long long>((std::numeric_limits<long>::max)()),
				static_cast<long long>((std::numeric_limits<int>::max)())));
		if (size_error || file_size > max_stb_size)
		{
			std::fclose(file);
			throw std::runtime_error(
				"Ogg Vorbis file '" + path + "' size is invalid or exceeds "
				"supported streaming limits.");
		}

		int error = VORBIS__no_error;
		stb_vorbis* decoder = stb_vorbis_open_file(file, 0, &error, nullptr);
		if (decoder == nullptr)
		{
			std::fclose(file);
			if (error == VORBIS_outofmem)
			{
				throw std::bad_alloc();
			}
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

	bool OggVorbisStream::rewind()
	{
		if (this->decoder_ == nullptr)
		{
			return false;
		}
		stb_vorbis* const vorbis = static_cast<stb_vorbis*>(this->decoder_);
		static_cast<void>(stb_vorbis_get_error(vorbis));
		stb_vorbis_flush_pushdata(vorbis);
		this->last_error_ = VORBIS__no_error;
		if (stb_vorbis_seek_start(vorbis) == 0)
		{
			this->last_error_ = stb_vorbis_get_error(vorbis);
			return false;
		}
		return true;
	}

	int OggVorbisStream::read_interleaved_stereo_float(float* out_stereo,
		int max_frames)
	{
		if (this->decoder_ == nullptr || out_stereo == nullptr ||
			max_frames <= 0)
		{
			return 0;
		}

		const int safe_frames = std::min(max_frames,
			(std::numeric_limits<int>::max)() / 2);
		stb_vorbis* const vorbis = static_cast<stb_vorbis*>(this->decoder_);
		int frames = 0;
		if (this->channels_ == 1)
		{
			frames = stb_vorbis_get_samples_float_interleaved(
				vorbis, 1, out_stereo, safe_frames);
			for (int i = frames - 1; i >= 0; --i)
			{
				const float sample = out_stereo[i];
				out_stereo[2 * i] = sample;
				out_stereo[2 * i + 1] = sample;
			}
		}
		else
		{
			frames = stb_vorbis_get_samples_float_interleaved(
				vorbis, 2, out_stereo, safe_frames * 2);
		}

		if (frames == 0)
		{
			this->last_error_ = stb_vorbis_get_error(vorbis);
			if (this->last_error_ == VORBIS_outofmem)
			{
				throw std::bad_alloc();
			}
		}
		else
		{
			this->last_error_ = VORBIS__no_error;
		}
		return frames;
	}

	int OggVorbisStream::read_looping_stereo_float(float* out_stereo,
		int max_frames, bool looping)
	{
		int frames = this->read_interleaved_stereo_float(out_stereo, max_frames);
		if (frames == 0 && this->last_error_ == VORBIS__no_error &&
			looping && this->rewind())
		{
			frames = this->read_interleaved_stereo_float(out_stereo, max_frames);
		}
		return frames;
	}
}
