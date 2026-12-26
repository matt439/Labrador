#pragma once

#include "engine/render/post_effect.h"
#include "engine/render/texture_data.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// Shared argument and state checks for engine/render/.
//
// They express the seam's contract rather than any backend's behaviour, so
// each backend calls these before its own work and none writes the messages
// itself. A caller that breaks one of these rules gets the same exception and
// wording in every configuration. Zero graphics API types appear here
// (engine/render/SEAM.md#4).

namespace labrador
{
	// Shared post-frame constant layout matching post_frame.hlsli / post_shader.h:
	// eleven float4s.
	struct PostFrameConstants
	{
		float output_size[4] = {};
		float scene_size[4] = {};
		float frame_terms[4] = {};
		float material_values[8][4] = {};
	};
	static_assert(sizeof(PostFrameConstants) == 11 * 4 * sizeof(float),
		"The post frame is eleven float4s, as post_frame.hlsli declares");
	static_assert(sizeof(PostFrameConstants::material_values) ==
		sizeof(PostValues::values),
		"PostValues fills the frame's material_values exactly");

	// Packs output/scene dimensions, the Y-flip term (`flip_y`), and material
	// values into PostFrameConstants.
	PostFrameConstants pack_post_frame_constants(float output_width,
		float output_height, float scene_width, float scene_height,
		bool flip_y, const PostValues& values);

	// Returns the effective built-in PostEffect for a single-pass chain,
	// substituting PostEffect::identity for a neutral CRT pass.
	PostEffect effective_post_effect(PostEffect requested,
		const PostValues& values);

	// Throws std::invalid_argument when a custom material is currently active
	// while updating built-in PostEffect values.
	void check_post_values_for_builtin(bool has_material_selection);

	// Throws std::invalid_argument for a view capacity below one.
	void check_view_capacity(int view_capacity);

	// Throws std::logic_error when `created` is false: device_info has no
	// truthful answer before create_device.
	void check_device_created(bool created);

	// A known device bound refuses either oversized positive dimension before
	// allocation. Unknown adds no dimension restriction; format, data and
	// positive-size validation still belong to their existing upload paths.
	void check_texture_dimension_limit(std::string_view name, int width,
		int height, std::optional<std::uint32_t> limit);

	// Validates TextureData dimensions, format, mip chain shape, per-level
	// stride/rows/size, and pixel-buffer bounds (overflow-safe) before any
	// backend allocates or reads texture bytes. Throws std::runtime_error
	// naming `name`.
	void check_texture_data(std::string_view name, const TextureData& texture);

	// Throws std::out_of_range for an index outside [0, view_count), naming
	// `caller` in the message.
	void check_view_index(int index, int view_count,
		std::string_view caller = "Renderer::view");

	// Throws std::out_of_range for a count outside [0, capacity].
	void check_view_count_in_capacity(int count, int capacity);

	// Throws std::logic_error saying that lowering the count to `count` would
	// drop view `dropped`, which has been drawn into this frame.
	[[noreturn]] void refuse_dropped_view(int count, int dropped);

	// set_post_effects' and set_post_values' refusals (renderer.h), the same
	// on every backend.
	void check_post_chain(std::span<const PostEffect> effects,
		bool frame_begun);
	void check_post_values(const std::vector<PostEffect>& chain,
		PostEffect effect, const PostValues& values);

	// begin_overlay's refusals: outside a frame, after submit(), a second call,
	// and no view left in the capacity for the overlay.
	void check_begin_overlay(bool frame_begun, bool frame_submitted,
		int overlay_start, int view_count, int capacity);


	// Renderer::set_view_count's two checks. `views` holds the capacity
	// create_device made and `current_count` is the count before this call.
	// `View` is the backend's DrawList::View; each has a `touched` flag that
	// says whether anything was drawn into it this frame.
	//
	// Lowering the count past a view that was drawn into strands that
	// recording: submit would not execute it. A backend that records into a
	// command list would also show those commands at the top of the next
	// frame's list. The check refuses the call instead.
	template <typename View>
	void check_view_count(int count, int current_count,
		const std::vector<std::unique_ptr<View>>& views)
	{
		check_view_count_in_capacity(count, static_cast<int>(views.size()));

		for (int i = count; i < current_count; i++)
		{
			if (views[static_cast<std::size_t>(i)]->touched)
			{
				refuse_dropped_view(count, i);
			}
		}
	}

	// Validates add_render_target's name, positive dimensions, live device,
	// outside-frame timing, and device texture dimension limit.
	void check_render_target_request(std::string_view name, int width,
		int height, bool has_device, bool frame_begun,
		std::optional<std::uint32_t> limit);

	// Validates set_view_target's frame phase, view index, and untouched view
	// preconditions before any backend mutates view state.
	void check_view_target_call(bool frame_begun, bool frame_submitted,
		int index, int view_count, bool touched);
}
