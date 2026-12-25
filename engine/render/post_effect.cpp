#include "engine/render/post_effect.h"

#include <cmath>
#include <stdexcept>
#include <string>

namespace labrador
{
	namespace
	{
		void check_finite(float value, const char* name)
		{
			if (!std::isfinite(value))
			{
				throw std::invalid_argument(std::string("CrtSettings::") +
					name + " is not a finite number.");
			}
		}

		void check_strength(float value, const char* name)
		{
			check_finite(value, name);
			if (value < 0.0f)
			{
				throw std::invalid_argument(std::string("CrtSettings::") +
					name + " is negative. Every CRT strength is zero or more, "
					"and zero turns that term off.");
			}
		}

		void check_unit(float value, const char* name)
		{
			check_strength(value, name);
			if (value > 1.0f)
			{
				throw std::invalid_argument(std::string("CrtSettings::") +
					name + " is above 1. It is a fraction from 0, off, to 1, "
					"full.");
			}
		}

		// The material's barrel, restated: centred runs -1..1 across the
		// screen. crt.hlsl's barrel() is the other copy.
		float barrel_scale(float centred_x, float centred_y, float curvature)
		{
			return 1.0f + curvature *
				(centred_x * centred_x + centred_y * centred_y);
		}
	}

	void PostValues::set_slot(int slot, float x, float y, float z, float w)
	{
		if (slot < 0 || slot >= 8)
		{
			throw std::out_of_range("PostValues::set_slot: slot " +
				std::to_string(slot) + " is outside [0, 7].");
		}
		const size_t base = static_cast<size_t>(slot) * 4u;
		this->values[base + 0u] = x;
		this->values[base + 1u] = y;
		this->values[base + 2u] = z;
		this->values[base + 3u] = w;
	}

	PostValues crt_values(const CrtSettings& settings,
		const Vector2F& back_buffer_size)
	{
		check_finite(settings.screen.x, "screen.x");
		check_finite(settings.screen.y, "screen.y");
		check_finite(settings.screen.width, "screen.width");
		check_finite(settings.screen.height, "screen.height");
		check_strength(settings.curvature, "curvature");
		check_strength(settings.scanline_count, "scanline_count");
		check_unit(settings.scanline_strength, "scanline_strength");
		check_unit(settings.mask_strength, "mask_strength");
		check_unit(settings.vignette, "vignette");
		check_strength(settings.aberration, "aberration");
		check_strength(settings.brightness, "brightness");

		if (!std::isfinite(back_buffer_size.x) ||
			!std::isfinite(back_buffer_size.y) ||
			!(back_buffer_size.x > 0.0f) || !(back_buffer_size.y > 0.0f))
		{
			throw std::invalid_argument("crt_values was given a back buffer "
				"with no area. Pass Renderer::back_buffer_size().");
		}
		if (!(settings.screen.width > 0.0f) || !(settings.screen.height > 0.0f))
		{
			throw std::invalid_argument("CrtSettings::screen has no area. Give "
				"the rectangle, in back-buffer pixels, the CRT is drawn over.");
		}
		if (settings.scanline_strength > 0.0f &&
			(!(settings.scanline_count > 0.0f) ||
				settings.screen.height / settings.scanline_count <
					min_pixels_per_scanline))
		{
			throw std::invalid_argument("CrtSettings::scanline_count is zero, "
				"or gives fewer than 4 output pixels a scanline at this screen "
				"height, which aliases into moire bands. With scanlines on, "
				"keep the count above zero and at most screen.height / 4.");
		}

		PostValues packed;
		std::array<float, 32>& packed_values = packed.values;
		packed_values[0] = settings.screen.x / back_buffer_size.x;
		packed_values[1] = settings.screen.y / back_buffer_size.y;
		packed_values[2] = settings.screen.width / back_buffer_size.x;
		packed_values[3] = settings.screen.height / back_buffer_size.y;
		packed_values[4] = settings.curvature;
		packed_values[5] = settings.scanline_count;
		packed_values[6] = settings.scanline_strength;
		packed_values[7] = settings.mask_strength;
		packed_values[8] = settings.vignette;
		packed_values[9] = settings.aberration;
		packed_values[10] = settings.brightness;
		for (size_t i = 0; i <= 10; ++i)
		{
			if (!std::isfinite(packed_values[i]))
			{
				throw std::invalid_argument(
					"crt_values produced a non-finite parameter after scaling.");
			}
		}
		return packed;
	}

	bool crt_values_are_neutral(const PostValues& values)
	{
		const std::array<float, 32>& packed_values = values.values;
		const bool no_screen = !(packed_values[2] > 0.0f) || !(packed_values[3] > 0.0f);
		const bool every_term_off = packed_values[4] == 0.0f && packed_values[6] == 0.0f &&
			packed_values[7] == 0.0f && packed_values[8] == 0.0f && packed_values[9] == 0.0f && packed_values[10] == 1.0f;
		return no_screen || every_term_off;
	}

	std::optional<Vector2F> crt_source_position(const CrtSettings& settings,
		const Vector2F& output_pixel)
	{
		const RectangleF& screen = settings.screen;
		if (!(screen.width > 0.0f) || !(screen.height > 0.0f))
		{
			return output_pixel;
		}
		const float local_x = (output_pixel.x - screen.x) / screen.width;
		const float local_y = (output_pixel.y - screen.y) / screen.height;
		if (!(local_x >= 0.0f && local_x <= 1.0f &&
			local_y >= 0.0f && local_y <= 1.0f))
		{
			return std::isfinite(output_pixel.x) && std::isfinite(output_pixel.y)
				? std::optional<Vector2F>(output_pixel)
				: std::nullopt;
		}

		const float centred_x = local_x * 2.0f - 1.0f;
		const float centred_y = local_y * 2.0f - 1.0f;
		const float scale = barrel_scale(centred_x, centred_y,
			settings.curvature);
		const float curved_x = centred_x * scale;
		const float curved_y = centred_y * scale;
		if (!(std::isfinite(curved_x) && std::isfinite(curved_y) &&
			std::fabs(curved_x) <= 1.0f && std::fabs(curved_y) <= 1.0f))
		{
			return std::nullopt;
		}

		return Vector2F(screen.x + (curved_x * 0.5f + 0.5f) * screen.width,
			screen.y + (curved_y * 0.5f + 0.5f) * screen.height);
	}
}
