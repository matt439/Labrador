#include "engine/render/renderer_checks.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <string>

namespace labrador
{
	PostFrameConstants pack_post_frame_constants(float output_width,
		float output_height, float scene_width, float scene_height,
		bool flip_y, const PostValues& values)
	{
		PostFrameConstants constants = {};
		constants.output_size[0] = output_width;
		constants.output_size[1] = output_height;
		constants.output_size[2] = output_width > 0.0f
			? 1.0f / output_width : 0.0f;
		constants.output_size[3] = output_height > 0.0f
			? 1.0f / output_height : 0.0f;
		constants.scene_size[0] = scene_width;
		constants.scene_size[1] = scene_height;
		constants.scene_size[2] = scene_width > 0.0f
			? 1.0f / scene_width : 0.0f;
		constants.scene_size[3] = scene_height > 0.0f
			? 1.0f / scene_height : 0.0f;
		constants.frame_terms[2] = flip_y ? -1.0f : 1.0f;
		std::memcpy(constants.material_values, values.values.data(),
			sizeof(constants.material_values));
		return constants;
	}

	PostEffect effective_post_effect(PostEffect requested,
		const PostValues& values)
	{
		if (requested == PostEffect::crt && crt_values_are_neutral(values))
		{
			return PostEffect::identity;
		}
		return requested;
	}

	void check_post_values_for_builtin(bool has_material_selection)
	{
		if (has_material_selection)
		{
			throw std::invalid_argument(
				"set_post_values(PostEffect, ...) cannot be called while a "
				"custom material is active.");
		}
	}

	void check_view_capacity(int view_capacity)
	{
		if (view_capacity < 1)
		{
			throw std::invalid_argument(
				"Renderer::create_device needs a view capacity of at least 1.");
		}
	}

	void check_device_created(bool created)
	{
		if (!created)
		{
			throw std::logic_error(
				"Renderer::device_info requires create_device.");
		}
	}

	void check_view_index(int index, int view_count, std::string_view caller)
	{
		if (index < 0 || index >= view_count)
		{
			throw std::out_of_range(std::string(caller) + "(" +
				std::to_string(index) + ") - this frame has " +
				std::to_string(view_count) + " views.");
		}
	}

	void check_texture_dimension_limit(std::string_view name, int width,
		int height, std::optional<std::uint32_t> limit)
	{
		if (limit.has_value() &&
			((width > 0 && static_cast<std::uint32_t>(width) > *limit) ||
			 (height > 0 && static_cast<std::uint32_t>(height) > *limit)))
		{
			throw std::runtime_error("Texture '" + std::string(name) + "' at " +
				std::to_string(width) + "x" + std::to_string(height) +
				" exceeds the selected device's 2D texture dimension limit of " +
				std::to_string(*limit) + " texels.");
		}
	}

	void check_texture_data(std::string_view name, const TextureData& texture)
	{
		const std::string context = "Texture '" + std::string(name) + "'";
		if (texture.width <= 0 || texture.height <= 0)
		{
			throw std::runtime_error(context +
				" must have positive width and height.");
		}
		if (texture.levels.empty())
		{
			throw std::runtime_error(context +
				" must contain at least one mip level.");
		}

		int expected_width = texture.width;
		int expected_height = texture.height;
		for (std::size_t i = 0; i < texture.levels.size(); ++i)
		{
			const TextureLevel& level = texture.levels[i];
			const std::string level_context =
				context + " level " + std::to_string(i);
			if (level.width != expected_width || level.height != expected_height)
			{
				throw std::runtime_error(level_context + " has dimensions " +
					std::to_string(level.width) + "x" +
					std::to_string(level.height) + ", expected " +
					std::to_string(expected_width) + "x" +
					std::to_string(expected_height) + ".");
			}

			const TextureLevel expected = texture_level(
				texture.format, expected_width, expected_height, level.offset,
				level_context);
			if (level.stride != expected.stride ||
				level.rows != expected.rows ||
				level.size != expected.size)
			{
				throw std::runtime_error(level_context +
					" layout does not match its format and dimensions.");
			}
			if (level.offset > texture.pixels.size() ||
				level.size > texture.pixels.size() - level.offset)
			{
				throw std::runtime_error(level_context +
					" exceeds the pixel buffer bounds.");
			}

			if (expected_width == 1 && expected_height == 1 &&
				i + 1 < texture.levels.size())
			{
				throw std::runtime_error(context +
					" has more mip levels than its dimensions allow.");
			}
			expected_width = std::max(1, expected_width / 2);
			expected_height = std::max(1, expected_height / 2);
		}
	}

	void check_view_count_in_capacity(int count, int capacity)
	{
		if (count < 0 || count > capacity)
		{
			throw std::out_of_range("Renderer::set_view_count(" +
				std::to_string(count) + ") is outside the capacity of " +
				std::to_string(capacity) + " create_device was given.");
		}
	}

	void refuse_dropped_view(int count, int dropped)
	{
		throw std::logic_error("Renderer::set_view_count(" +
			std::to_string(count) + ") would drop view " +
			std::to_string(dropped) + ", which has already been drawn into "
			"this frame.");
	}

	void check_post_chain(std::span<const PostEffect> effects,
		bool frame_begun)
	{
		if (frame_begun)
		{
			throw std::logic_error("set_post_effects was called inside a "
				"frame. The chain decides what every view draws into, which is "
				"bound as the frame's views are declared; set it before "
				"begin_frame or after end_frame.");
		}
		// One material a frame until multi-pass chains exist
		// (docs/effects.md#13).
		if (effects.size() > 1)
		{
			throw std::invalid_argument("set_post_effects was given more than "
				"one effect; this build draws a chain of at most one.");
		}
		for (const PostEffect effect : effects)
		{
			if (effect != PostEffect::identity && effect != PostEffect::crt)
			{
				throw std::invalid_argument("set_post_effects received an unknown effect.");
			}
		}
	}

	void check_post_values(const std::vector<PostEffect>& chain,
		PostEffect effect, const PostValues& values)
	{
		if (std::find(chain.begin(), chain.end(), effect) == chain.end())
		{
			throw std::invalid_argument("set_post_values was given an effect "
				"the chain does not contain. Add it with set_post_effects "
				"first.");
		}
		for (const float value : values.values)
		{
			if (!std::isfinite(value))
			{
				throw std::invalid_argument("set_post_values was given a value "
					"that is not a finite number.");
			}
		}
	}

	void check_begin_overlay(bool frame_begun, bool frame_submitted,
		int overlay_start, int view_count, int capacity)
	{
		if (!frame_begun || frame_submitted)
		{
			throw std::logic_error("begin_overlay was called outside a frame "
				"or after submit. Call it between begin_frame and submit.");
		}
		if (overlay_start >= 0)
		{
			throw std::logic_error("begin_overlay was called twice in one frame. "
				"Every view declared after the first call is already an overlay "
				"view.");
		}
		if (view_count >= capacity)
		{
			throw std::out_of_range("begin_overlay needs one more view than "
				"the frame has declared, and the capacity given to "
				"create_device has none to spare. Raise the view capacity by "
				"one.");
		}
	}

	void check_render_target_request(std::string_view name, int width,
		int height, bool has_device, bool frame_begun,
		std::optional<std::uint32_t> limit)
	{
		if (name.empty() || name.find('\0') != std::string_view::npos)
		{
			throw std::invalid_argument(
				"add_render_target - name must be non-empty and NUL-free.");
		}
		if (width <= 0 || height <= 0)
		{
			throw std::invalid_argument(
				"add_render_target - width and height must be positive.");
		}
		if (!has_device)
		{
			throw std::logic_error(
				"add_render_target - called before create_device.");
		}
		if (frame_begun)
		{
			throw std::logic_error(
				"add_render_target - cannot create a render target inside an open frame.");
		}
		check_texture_dimension_limit(name, width, height, limit);
	}

	void check_view_target_call(bool frame_begun, bool frame_submitted,
		int index, int view_count, bool touched)
	{
		if (!frame_begun || frame_submitted)
		{
			throw std::logic_error(
				"Renderer::set_view_target - must be called inside an open frame before submit().");
		}
		check_view_index(index, view_count, "Renderer::set_view_target");
		if (touched)
		{
			throw std::logic_error(
				"Renderer::set_view_target - cannot change target after drawing into view " +
				std::to_string(index) + ".");
		}
	}
}
