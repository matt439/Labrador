#include "engine/render/png_file.h"

#include "engine/core/byte_reader.h"
#include "engine/render/texture_format.h"

#include <lodepng.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace labrador
{
	namespace
	{
		constexpr size_t max_png_icc_bytes = 262144u;

		struct LodePngBufferDeleter
		{
			void operator()(unsigned char* buffer) const noexcept
			{
				std::free(buffer);
			}
		};

		size_t max_png_inflated_size(unsigned width, unsigned height,
			const LodePNGColorMode& color, unsigned interlace_method)
		{
			const unsigned bpp = lodepng_get_bpp(&color);
			const uint64_t bits_per_pixel = bpp > 0u ? static_cast<uint64_t>(bpp) : 64u;
			uint64_t total = 0;

			if (interlace_method == 1u)
			{
				// Adam7 pass starting offsets and strides.
				constexpr unsigned start_x[7] = { 0, 4, 0, 2, 0, 1, 0 };
				constexpr unsigned start_y[7] = { 0, 0, 4, 0, 2, 0, 1 };
				constexpr unsigned step_x[7] = { 8, 8, 4, 4, 2, 2, 1 };
				constexpr unsigned step_y[7] = { 8, 8, 8, 4, 4, 2, 2 };
				for (int pass = 0; pass < 7; ++pass)
				{
					if (width <= start_x[pass] || height <= start_y[pass])
					{
						continue;
					}
					const uint64_t pass_w =
						(static_cast<uint64_t>(width) - start_x[pass] + step_x[pass] - 1u) /
						step_x[pass];
					const uint64_t pass_h =
						(static_cast<uint64_t>(height) - start_y[pass] + step_y[pass] - 1u) /
						step_y[pass];
					const uint64_t row_bytes = (pass_w * bits_per_pixel + 7u) / 8u;
					total += pass_h * (row_bytes + 1u);
				}
			}
			else
			{
				const uint64_t row_bytes =
					(static_cast<uint64_t>(width) * bits_per_pixel + 7u) / 8u;
				total = static_cast<uint64_t>(height) * (row_bytes + 1u);
			}

			return total > (std::numeric_limits<size_t>::max)()
				? (std::numeric_limits<size_t>::max)()
				: static_cast<size_t>(total);
		}
	}

	TextureData read_png_file(const std::string& path)
	{
		return decode_png(read_file_bytes(path), path);
	}

	TextureData decode_png(const std::vector<unsigned char>& bytes,
		const std::string& context)
	{
		// The header first, because the decoder allocates width * height * 4
		// from it before inflating anything: a zero-filled picture tens of
		// thousands of pixels a side compresses to a megabyte or two and asks
		// for gigabytes.
		unsigned width = 0;
		unsigned height = 0;
		lodepng::State inspect_state;
		inspect_state.decoder.read_text_chunks = 0;
		inspect_state.decoder.remember_unknown_chunks = 0;
		inspect_state.decoder.max_icc_size = max_png_icc_bytes;

		const unsigned unreadable = lodepng_inspect(&width, &height, &inspect_state,
			bytes.data(), bytes.size());
		if (unreadable != 0)
		{
			throw std::runtime_error(context + ": not a PNG this engine can read: " +
				lodepng_error_text(unreadable));
		}

		const unsigned largest = static_cast<unsigned>(max_texture_dimension);
		if (width == 0 || height == 0 || width > largest || height > largest)
		{
			throw std::runtime_error(context + ": a PNG of " +
				std::to_string(width) + " by " + std::to_string(height) +
				" pixels has no texture size: each side must be 1 to " +
				std::to_string(max_texture_dimension));
		}

		// Use a fresh State for decode so inspected metadata never leaks into
		// the decode path, and bound inflate output strictly to the filtered
		// scanline byte budget for the inspected dimensions, colour mode and
		// interlacing method.
		lodepng::State decode_state;
		decode_state.decoder.read_text_chunks = 0;
		decode_state.decoder.remember_unknown_chunks = 0;
		decode_state.decoder.max_icc_size = max_png_icc_bytes;
		decode_state.info_raw.colortype = LCT_RGBA;
		decode_state.info_raw.bitdepth = 8;
		decode_state.decoder.zlibsettings.max_output_size = max_png_inflated_size(
			width, height, inspect_state.info_png.color,
			inspect_state.info_png.interlace_method);

		unsigned char* raw_pixels = nullptr;
		unsigned decoded_width = 0;
		unsigned decoded_height = 0;
		const unsigned failed = lodepng_decode(&raw_pixels, &decoded_width,
			&decoded_height, &decode_state, bytes.data(), bytes.size());
		const std::unique_ptr<unsigned char, LodePngBufferDeleter> owned_pixels(
			raw_pixels);
		if (failed != 0)
		{
			throw std::runtime_error(context + ": not a PNG this engine can read: " +
				lodepng_error_text(failed));
		}
		if (decoded_width != width || decoded_height != height)
		{
			throw std::runtime_error(context +
				": the decoded PNG is not the size its header gives");
		}

		const size_t pixel_bytes =
			static_cast<size_t>(decoded_width) *
			static_cast<size_t>(decoded_height) * 4u;
		std::vector<unsigned char> rgba(raw_pixels, raw_pixels + pixel_bytes);

		// Premultiplied, rounded to nearest: (c * a + 127) / 255 is exact for
		// a = 255 and a = 0, and never above a, so an opaque pixel keeps its
		// colour and a clear one adds nothing when drawn.
		for (size_t pixel = 0; pixel + 3 < rgba.size(); pixel += 4)
		{
			const unsigned alpha = rgba[pixel + 3];
			for (size_t channel = 0; channel < 3; ++channel)
			{
				const unsigned value = rgba[pixel + channel];
				rgba[pixel + channel] =
					static_cast<unsigned char>((value * alpha + 127u) / 255u);
			}
		}

		TextureData texture;
		texture.width = static_cast<int>(width);
		texture.height = static_cast<int>(height);
		texture.format = TextureFormat::r8g8b8a8_unorm;
		texture.levels.push_back(texture_level(texture.format, texture.width,
			texture.height, 0, context));
		if (texture.levels.front().size != rgba.size())
		{
			throw std::runtime_error(context +
				": the decoded PNG is not the size its header gives");
		}
		texture.pixels = std::move(rgba);
		return texture;
	}
}
