#include <doctest/doctest.h>

#include "engine/audio/ogg_vorbis_stream.h"

#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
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
			const double s = static_cast<double>(chunk[static_cast<std::size_t>(i)]);
			energy += s * s;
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
}

TEST_CASE("OggVorbisStream rejects missing and corrupt files with named exceptions")
{
	CHECK_THROWS_AS(
		OggVorbisStream::open_file("./content/does_not_exist.ogg"),
		std::out_of_range);

	const std::filesystem::path bad_path =
		std::filesystem::temp_directory_path() / "labrador_bad_vorbis.ogg";
	{
		std::ofstream out(bad_path, std::ios::binary);
		out << "not an ogg vorbis stream";
	}
	CHECK_THROWS_AS(
		OggVorbisStream::open_file(bad_path.generic_string()),
		std::runtime_error);
	CHECK_THROWS_AS(
		OggVorbisStream::open_file(
			std::filesystem::temp_directory_path().generic_string()),
		std::runtime_error);
	std::error_code ec;
	std::filesystem::remove(bad_path, ec);
}
