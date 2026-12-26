#include <doctest/doctest.h>

#include "engine/audio/ogg_vorbis_stream.h"
#include "engine/core/byte_reader.h"
#include "engine/core/file_path.h"
#include "tests/scratch_file.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace labrador::detail;

TEST_CASE("OggVorbisStream decodes stereo 48 kHz tone.ogg incrementally and rewinds cleanly")
{
	OggVorbisStream stream = OggVorbisStream::open_file("./content/tone.ogg");
	CHECK(stream.is_open());
	CHECK(stream.channels() == 2);
	CHECK(stream.sample_rate() == 48000);

	constexpr int chunk_frames = 1024;
	std::vector<float> chunk(static_cast<std::size_t>(chunk_frames) * 2u, 0.0f);
	std::vector<float> first_chunk;
	int total_frames = 0;
	double energy = 0.0;

	while (true)
	{
		const int got = stream.read_interleaved_stereo_float(chunk.data(),
			chunk_frames);
		if (got == 0)
		{
			break;
		}
		if (first_chunk.empty())
		{
			first_chunk.assign(chunk.begin(),
				chunk.begin() + static_cast<std::ptrdiff_t>(got) * 2);
		}
		for (int i = 0; i < got * 2; ++i)
		{
			const double sample = static_cast<double>(chunk[static_cast<std::size_t>(i)]);
			energy += sample * sample;
		}
		total_frames += got;
	}

	// 0.35 s at 48 kHz is ~16800 frames; ffmpeg's default sine amplitude is 0.1
	// (RMS ~0.0707), so > 0.04 confirms non-silent decoded audio.
	CHECK(total_frames >= 16000);
	CHECK(total_frames <= 18000);
	const double rms = std::sqrt(energy / static_cast<double>(total_frames * 2));
	CHECK(rms > 0.04);

	// Rewind reproduces the exact initial frames.
	CHECK(stream.rewind());
	std::vector<float> second_chunk(first_chunk.size(), 0.0f);
	const int re_read = stream.read_interleaved_stereo_float(
		second_chunk.data(), static_cast<int>(first_chunk.size() / 2u));
	REQUIRE(re_read == static_cast<int>(first_chunk.size() / 2u));
	CHECK(second_chunk == first_chunk);

	// Rewind + move construction/assignment transfer ownership and close the source.
	CHECK(stream.rewind());
	OggVorbisStream moved(std::move(stream));
	CHECK_FALSE(stream.is_open());
	CHECK(stream.read_interleaved_stereo_float(second_chunk.data(), chunk_frames) == 0);
	CHECK(moved.is_open());
	OggVorbisStream assigned;
	assigned = std::move(moved);
	CHECK_FALSE(moved.is_open());
	CHECK(assigned.is_open());
	OggVorbisStream empty;
	CHECK_FALSE(empty.is_open());
	CHECK(empty.read_interleaved_stereo_float(nullptr, 0) == 0);
}

TEST_CASE("OggVorbisStream rejects missing and corrupt files with named exceptions")
{
	CHECK_THROWS_AS(
		OggVorbisStream::open_file("./content/does_not_exist.ogg"),
		std::out_of_range);

	const labrador_tests::ScratchFile bad("bad_vorbis.ogg", "not an ogg vorbis stream");
	CHECK_THROWS_AS(
		OggVorbisStream::open_file(bad.path()),
		std::runtime_error);
	CHECK_THROWS_AS(
		OggVorbisStream::open_file(
			labrador::path_to_utf8(std::filesystem::temp_directory_path())),
		std::runtime_error);
}

TEST_CASE("OggVorbisStream loops cleanly on EOF and preserves mid-stream errors without looping")
{
	OggVorbisStream clean = OggVorbisStream::open_file("./content/tone.ogg");
	constexpr int chunk_frames = 4096;
	std::vector<float> buffer(static_cast<std::size_t>(chunk_frames) * 2u, 0.0f);
	int total = 0;
	for (int i = 0; i < 8; ++i)
	{
		const int got = clean.read_looping_stereo_float(
			buffer.data(), chunk_frames, true);
		REQUIRE(got > 0);
		total += got;
	}
	CHECK(total > 18000);
	CHECK(clean.last_error() == 0);

	std::vector<unsigned char> damaged =
		labrador::read_file_bytes("./content/tone.ogg");
	REQUIRE(damaged.size() > 4000u);
	// Clear PAGEFLAG_last_page on the final Ogg page and append non-Ogg bytes
	// so open_file succeeds and decoding hits VORBIS_missing_capture_pattern.
	size_t last_page = 0;
	for (size_t i = 0; i + 5 < damaged.size(); ++i)
	{
		if (damaged[i] == 'O' && damaged[i + 1] == 'g' &&
			damaged[i + 2] == 'g' && damaged[i + 3] == 'S')
		{
			last_page = i;
		}
	}
	REQUIRE(last_page > 0u);
	damaged[last_page + 5u] = static_cast<unsigned char>(
		damaged[last_page + 5u] & ~0x04u);
	damaged.insert(damaged.end(), 32u, static_cast<unsigned char>('X'));
	const labrador_tests::ScratchFile truncated("truncated_vorbis.ogg", damaged);
	OggVorbisStream corrupt = OggVorbisStream::open_file(truncated.path());
	int saw_eof = 0;
	for (int i = 0; i < 16; ++i)
	{
		const int got = corrupt.read_looping_stereo_float(
			buffer.data(), chunk_frames, true);
		if (got == 0)
		{
			saw_eof = 1;
			break;
		}
	}
	CHECK(saw_eof == 1);
	CHECK(corrupt.last_error() != 0);
}

TEST_CASE("OggVorbisStream rewind after non-frame-aligned prefix replays bit-identically")
{
	OggVorbisStream stream = OggVorbisStream::open_file("./content/tone.ogg");
	std::vector<float> first(500u * 2u, 0.0f);
	const int first_frames = stream.read_interleaved_stereo_float(first.data(), 500);
	REQUIRE(first_frames == 500);

	REQUIRE(stream.rewind());
	std::vector<float> replayed(500u * 2u, 0.0f);
	const int replayed_frames = stream.read_interleaved_stereo_float(replayed.data(), 500);
	REQUIRE(replayed_frames == 500);
	CHECK(first == replayed);
}

namespace
{
	std::vector<unsigned char> build_ogg_page(
		const std::vector<unsigned char>& body,
		unsigned char header_type,
		std::uint32_t serial,
		std::uint32_t page_seq)
	{
		std::vector<unsigned char> page;
		page.insert(page.end(), { 'O', 'g', 'g', 'S', 0, header_type });
		for (int i = 0; i < 8; ++i) page.push_back(0); // granule_position
		for (int i = 0; i < 4; ++i) page.push_back(static_cast<unsigned char>((serial >> (8 * i)) & 0xFFu));
		for (int i = 0; i < 4; ++i) page.push_back(static_cast<unsigned char>((page_seq >> (8 * i)) & 0xFFu));
		for (int i = 0; i < 4; ++i) page.push_back(0); // CRC (pre-parser checks structure/bounds)

		std::vector<unsigned char> lacing;
		std::size_t rem = body.size();
		while (rem >= 255u)
		{
			lacing.push_back(255u);
			rem -= 255u;
		}
		lacing.push_back(static_cast<unsigned char>(rem));
		page.push_back(static_cast<unsigned char>(lacing.size()));
		page.insert(page.end(), lacing.begin(), lacing.end());
		page.insert(page.end(), body.begin(), body.end());
		return page;
	}

	std::string write_temp_ogg(const char* name, const std::vector<unsigned char>& bytes)
	{
		const std::filesystem::path path = std::filesystem::temp_directory_path() / name;
		std::ofstream out(path, std::ios::binary | std::ios::trunc);
		out.write(reinterpret_cast<const char*>(bytes.data()),
			static_cast<std::streamsize>(bytes.size()));
		return path.string();
	}

	std::vector<unsigned char> valid_vorbis_id_packet()
	{
		std::vector<unsigned char> id(30, 0);
		id[0] = 0x01;
		id[1] = 'v'; id[2] = 'o'; id[3] = 'r'; id[4] = 'b'; id[5] = 'i'; id[6] = 's';
		id[11] = 1; // mono
		// 44100 = 0x0000AC44 LE
		id[12] = 0x44; id[13] = 0xAC; id[14] = 0x00; id[15] = 0x00;
		id[28] = 0xB8; // bs0 = 8 (256), bs1 = 11 (2048)
		id[29] = 0x01; // framing
		return id;
	}
}

TEST_CASE("OggVorbisStream rejects crafted comment header overflows before stb_vorbis")
{
	const auto append_u32 = [](std::vector<unsigned char>& out, std::uint32_t v)
	{
		for (int i = 0; i < 4; ++i)
		{
			out.push_back(static_cast<unsigned char>((v >> (8 * i)) & 0xFFu));
		}
	};

	const std::vector<unsigned char> p0 = build_ogg_page(valid_vorbis_id_packet(), 0x02, 1, 0);
	const std::vector<unsigned char> p2 = build_ogg_page({ 0x05, 'v', 'o', 'r', 'b', 'i', 's', 0 }, 0x04, 1, 2);

	SUBCASE("huge comment_list_length (0x20000001) rejected")
	{
		std::vector<unsigned char> comment = { 0x03, 'v', 'o', 'r', 'b', 'i', 's' };
		append_u32(comment, 0);          // vendor_length
		append_u32(comment, 0x20000001u); // integer truncation bomb in stb_vorbis
		comment.push_back(1);
		std::vector<unsigned char> bytes = p0;
		const std::vector<unsigned char> p1 = build_ogg_page(comment, 0x00, 1, 1);
		bytes.insert(bytes.end(), p1.begin(), p1.end());
		bytes.insert(bytes.end(), p2.begin(), p2.end());
		const std::string path = write_temp_ogg("labrador_bad_comment_count.ogg", bytes);
		CHECK_THROWS_AS(OggVorbisStream::open_file(path), std::runtime_error);
		std::error_code ignored;
		std::filesystem::remove(path, ignored);
	}

	SUBCASE("huge vendor_length (0x7FFFFFFF) rejected")
	{
		std::vector<unsigned char> comment = { 0x03, 'v', 'o', 'r', 'b', 'i', 's' };
		append_u32(comment, 0x7FFFFFFFu);
		append_u32(comment, 0);
		comment.push_back(1);
		std::vector<unsigned char> bytes = p0;
		const std::vector<unsigned char> p1 = build_ogg_page(comment, 0x00, 1, 1);
		bytes.insert(bytes.end(), p1.begin(), p1.end());
		bytes.insert(bytes.end(), p2.begin(), p2.end());
		const std::string path = write_temp_ogg("labrador_bad_vendor_len.ogg", bytes);
		CHECK_THROWS_AS(OggVorbisStream::open_file(path), std::runtime_error);
		std::error_code ignored;
		std::filesystem::remove(path, ignored);
	}

	SUBCASE("read_looping_stereo_float with zero max_frames or null buffer is a no-op")
	{
		OggVorbisStream stream = OggVorbisStream::open_file("./content/tone.ogg");
		float buf[2] = {};
		CHECK(stream.read_looping_stereo_float(buf, 0, true) == 0);
		CHECK(stream.read_looping_stereo_float(nullptr, 10, true) == 0);
	}

	SUBCASE("rejects embedded NUL path, >2 channels, and out-of-range sample rates")
	{
		CHECK_THROWS_AS(OggVorbisStream::open_file(std::string("a\0b.ogg", 7)), std::invalid_argument);

		std::vector<unsigned char> comment = { 0x03, 'v', 'o', 'r', 'b', 'i', 's' };
		append_u32(comment, 0);
		append_u32(comment, 0);
		comment.push_back(1);
		const std::vector<unsigned char> p1 = build_ogg_page(comment, 0x00, 1, 1);

		const auto check_bad_id = [&](unsigned char channels, std::uint32_t rate, const char* filename)
		{
			std::vector<unsigned char> id = valid_vorbis_id_packet();
			id[11] = channels;
			id[12] = static_cast<unsigned char>(rate & 0xFFu);
			id[13] = static_cast<unsigned char>((rate >> 8) & 0xFFu);
			id[14] = static_cast<unsigned char>((rate >> 16) & 0xFFu);
			id[15] = static_cast<unsigned char>((rate >> 24) & 0xFFu);
			std::vector<unsigned char> bytes = build_ogg_page(id, 0x02, 1, 0);
			bytes.insert(bytes.end(), p1.begin(), p1.end());
			bytes.insert(bytes.end(), p2.begin(), p2.end());
			const std::string path = write_temp_ogg(filename, bytes);
			CHECK_THROWS_AS(OggVorbisStream::open_file(path), std::runtime_error);
			std::error_code ignored;
			std::filesystem::remove(path, ignored);
		};
		check_bad_id(3, 44100, "labrador_bad_channels.ogg");
		check_bad_id(1, 4000, "labrador_bad_rate_low.ogg");
		check_bad_id(1, 192000, "labrador_bad_rate_high.ogg");
	}
}
