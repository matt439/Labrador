#include "engine/audio/ogg_vorbis_stream.h"

#include "engine/core/file_path.h"

#define STB_VORBIS_HEADER_ONLY
#include <stb_vorbis.c>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <limits>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>

namespace labrador::detail
{
	namespace
	{
		constexpr std::size_t max_vorbis_header_bytes = 4u * 1024u * 1024u;
		constexpr std::uint32_t max_vorbis_comment_string_bytes = 1024u * 1024u;
		constexpr std::uint32_t max_vorbis_comment_count = 65536u;

		std::uint32_t read_u32_le(const std::uint8_t* bytes) noexcept
		{
			return static_cast<std::uint32_t>(bytes[0]) |
				(static_cast<std::uint32_t>(bytes[1]) << 8u) |
				(static_cast<std::uint32_t>(bytes[2]) << 16u) |
				(static_cast<std::uint32_t>(bytes[3]) << 24u);
		}

		// Pre-validates the first three Ogg Vorbis header packets before
		// handing the FILE* to stb_vorbis_open_file (which truncates
		// comment_list_length * sizeof(char*) and string lengths + 1 into
		// signed 32-bit int allocations in setup_malloc).
		void validate_ogg_vorbis_headers(FILE* file, std::uintmax_t file_size,
			const std::string& path)
		{
			std::uintmax_t total_read = 0;
			std::uint32_t stream_serial = 0;
			bool have_serial = false;
			bool in_packet = false;
			std::vector<std::vector<std::uint8_t>> packets;
			packets.reserve(3);
			std::vector<std::uint8_t> current_packet;

			auto fail = [&path](const std::string& reason) -> void
			{
				throw std::runtime_error("Invalid Ogg Vorbis file '" + path +
					"': " + reason);
			};

			auto read_exact = [&](void* dest, std::size_t count) -> bool
			{
				if (count > max_vorbis_header_bytes ||
					total_read > file_size ||
					count > file_size - total_read ||
					total_read > max_vorbis_header_bytes - count)
				{
					return false;
				}
				if (count == 0)
				{
					return true;
				}
				const std::size_t got = std::fread(dest, 1, count, file);
				if (got != count)
				{
					return false;
				}
				total_read += count;
				return true;
			};

			while (packets.size() < 3)
			{
				std::array<std::uint8_t, 27> header{};
				if (!read_exact(header.data(), header.size()))
				{
					fail("truncated or oversized Ogg page header.");
				}
				if (std::memcmp(header.data(), "OggS", 4) != 0 ||
					header[4] != 0u)
				{
					fail("bad Ogg capture pattern or stream version.");
				}
				const std::uint8_t header_type = header[5];
				const bool is_continuation = (header_type & 0x01u) != 0u;
				const bool is_bos = (header_type & 0x02u) != 0u;
				const std::uint32_t serial = read_u32_le(header.data() + 14);
				if (!have_serial)
				{
					if (!is_bos || is_continuation)
					{
						fail("first Ogg page must be BOS and non-continuation.");
					}
					stream_serial = serial;
					have_serial = true;
				}
				else
				{
					if (serial != stream_serial)
					{
						fail("unexpected logical bitstream serial in header.");
					}
					if (is_continuation != in_packet)
					{
						fail("Ogg continuation flag does not match packet boundary.");
					}
				}

				const std::size_t segment_count = header[26];
				std::vector<std::uint8_t> lacing(segment_count);
				if (!read_exact(lacing.data(), segment_count))
				{
					fail("truncated Ogg segment table.");
				}

				for (const std::uint8_t seg : lacing)
				{
					if (packets.size() >= 3)
					{
						break;
					}
					const std::size_t old_size = current_packet.size();
					if (old_size > max_vorbis_header_bytes - seg)
					{
						fail("Vorbis header packet exceeds size limit.");
					}
					current_packet.resize(old_size + seg);
					if (!read_exact(current_packet.data() + old_size, seg))
					{
						fail("truncated Ogg page body.");
					}
					in_packet = (seg == 255u);
					if (!in_packet)
					{
						packets.push_back(std::move(current_packet));
						current_packet.clear();
					}
				}
			}

			// Packet 0: identification header (30 bytes).
			const std::vector<std::uint8_t>& id = packets[0];
			const std::array<std::uint8_t, 7> id_magic = {
				0x01u, 'v', 'o', 'r', 'b', 'i', 's'
			};
			if (id.size() != 30u ||
				std::memcmp(id.data(), id_magic.data(), id_magic.size()) != 0)
			{
				fail("malformed Vorbis identification header.");
			}
			if (read_u32_le(id.data() + 7) != 0u)
			{
				fail("unsupported Vorbis version.");
			}
			const int channels = static_cast<int>(id[11]);
			if (channels < 1 || channels > 2)
			{
				fail("only mono (1) and stereo (2) channels are supported.");
			}
			const std::uint32_t sample_rate = read_u32_le(id.data() + 12);
			if (sample_rate < 8000u || sample_rate > 96000u)
			{
				fail("sample rate outside supported range 8000..96000 Hz.");
			}
			const std::uint8_t bs0 = id[28] & 0x0Fu;
			const std::uint8_t bs1 = (id[28] >> 4u) & 0x0Fu;
			if (bs0 < 6u || bs0 > 13u || bs1 < 6u || bs1 > 13u || bs0 > bs1 ||
				(id[29] & 0x01u) == 0u)
			{
				fail("invalid Vorbis blocksize or framing bit.");
			}

			// Packet 1: comment header.
			const std::vector<std::uint8_t>& comment = packets[1];
			const std::array<std::uint8_t, 7> comment_magic = {
				0x03u, 'v', 'o', 'r', 'b', 'i', 's'
			};
			if (comment.size() < 16u ||
				std::memcmp(comment.data(), comment_magic.data(),
					comment_magic.size()) != 0)
			{
				fail("malformed Vorbis comment header.");
			}
			std::size_t pos = 7u;
			const std::uint32_t vendor_len = read_u32_le(comment.data() + pos);
			pos += 4u;
			if (vendor_len > max_vorbis_comment_string_bytes ||
				vendor_len > comment.size() - pos)
			{
				fail("Vorbis vendor string length exceeds packet bounds or limit.");
			}
			pos += vendor_len;
			if (comment.size() - pos < 4u)
			{
				fail("truncated Vorbis comment count.");
			}
			const std::uint32_t comment_count = read_u32_le(comment.data() + pos);
			pos += 4u;
			if (comment_count > max_vorbis_comment_count ||
				static_cast<std::uint64_t>(comment_count) * 4u >
					static_cast<std::uint64_t>(comment.size() - pos))
			{
				fail("Vorbis comment list length exceeds packet bounds or limit.");
			}
			std::uint64_t total_alloc =
				static_cast<std::uint64_t>(vendor_len) + 1u +
				static_cast<std::uint64_t>(comment_count) * 8u;
			for (std::uint32_t i = 0; i < comment_count; ++i)
			{
				if (comment.size() - pos < 4u)
				{
					fail("truncated Vorbis comment length.");
				}
				const std::uint32_t len = read_u32_le(comment.data() + pos);
				pos += 4u;
				if (len > max_vorbis_comment_string_bytes ||
					len > comment.size() - pos)
				{
					fail("Vorbis comment string length exceeds packet bounds or limit.");
				}
				pos += len;
				total_alloc += static_cast<std::uint64_t>(len) + 1u;
				if (total_alloc > max_vorbis_header_bytes)
				{
					fail("Vorbis comment header exceeds memory safety limit.");
				}
			}
			if (pos >= comment.size() || (comment[pos] & 0x01u) == 0u)
			{
				fail("missing Vorbis comment framing bit.");
			}

			// Packet 2: setup header.
			const std::vector<std::uint8_t>& setup = packets[2];
			const std::array<std::uint8_t, 7> setup_magic = {
				0x05u, 'v', 'o', 'r', 'b', 'i', 's'
			};
			if (setup.size() < 7u ||
				std::memcmp(setup.data(), setup_magic.data(),
					setup_magic.size()) != 0)
			{
				fail("malformed Vorbis setup header.");
			}

			if (std::fseek(file, 0, SEEK_SET) != 0)
			{
				fail("could not rewind stream after header validation.");
			}
			std::clearerr(file);
		}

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

		try
		{
			validate_ogg_vorbis_headers(file, file_size, path);
		}
		catch (...)
		{
			std::fclose(file);
			throw;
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

		const int pump_error = stb_vorbis_get_error(decoder);
		if (pump_error != VORBIS__no_error)
		{
			stb_vorbis_close(decoder);
			std::fclose(file);
			if (pump_error == VORBIS_outofmem)
			{
				throw std::bad_alloc();
			}
			throw std::runtime_error(
				"Could not decode first frame of Ogg Vorbis file '" + path +
				"' (stb_vorbis error " + std::to_string(pump_error) + ").");
		}
		stb_vorbis_flush_pushdata(decoder);
		if (stb_vorbis_seek_start(decoder) == 0)
		{
			const int seek_error = stb_vorbis_get_error(decoder);
			stb_vorbis_close(decoder);
			std::fclose(file);
			if (seek_error == VORBIS_outofmem)
			{
				throw std::bad_alloc();
			}
			throw std::runtime_error(
				"Ogg Vorbis file '" + path +
				"' cannot seek to its first audio frame (stb_vorbis error " +
				std::to_string(seek_error) + ").");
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
		if (this->decoder_ == nullptr || out_stereo == nullptr ||
			max_frames <= 0)
		{
			return 0;
		}
		int frames = this->read_interleaved_stereo_float(out_stereo, max_frames);
		if (frames == 0 && this->last_error_ == VORBIS__no_error &&
			looping && this->rewind())
		{
			frames = this->read_interleaved_stereo_float(out_stereo, max_frames);
		}
		return frames;
	}
}
