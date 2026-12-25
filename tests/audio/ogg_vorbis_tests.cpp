#include <doctest/doctest.h>

#include "engine/audio/ogg_vorbis_stream.h"
#include "engine/core/byte_reader.h"
#include "engine/core/file_path.h"
#include "tests/scratch_file.h"

#include <cmath>
#include <cstddef>
#include <filesystem>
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
