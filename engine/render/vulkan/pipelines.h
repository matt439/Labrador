#pragma once

#include "engine/render/material_table.h"
#include "engine/render/renderer.h"
#include "engine/render/vulkan/device_resources.h"

#include <cstdint>
#include <vector>

namespace labrador
{
	// The post frame's registers under its binding shifts, b+0, t+1 and
	// s+5 (engine/CMakeLists.txt; docs/effects.md#6.3).
	inline constexpr uint32_t post_frame_binding = 0;
	inline constexpr uint32_t post_input_0_binding = 1;
	inline constexpr uint32_t post_point_sampler_binding = 5;
	inline constexpr uint32_t post_linear_sampler_binding = 6;

	// Backend-private owner for the static Vulkan sprite and post pipelines,
	// descriptor-set layouts, samplers and quad index buffer.
	class VulkanPipelines
	{
	public:
		// SHARED BY EVERY VIEW, because nothing writes to any of them once they
		// are made. The index buffer is the same two triangles per sprite for
		// every sprite there will ever be, uploaded once at device creation.
		VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
		VkPipelineLayout pipeline_layout = VK_NULL_HANDLE;
		VkPipeline pipeline = VK_NULL_HANDLE;
		VkSampler point_sampler = VK_NULL_HANDLE;
		VkSampler linear_sampler = VK_NULL_HANDLE;
		VulkanBuffer indices;

		// The post frame's layout: b0, t0, s0 and s1 at bindings 0, 1, 5 and
		// 6 (docs/effects.md#6.3), and one pipeline per material, made with
		// the device whether or not a chain is set.
		VkDescriptorSetLayout post_set_layout = VK_NULL_HANDLE;
		VkPipelineLayout post_pipeline_layout = VK_NULL_HANDLE;
		VkPipeline post_identity_pipeline = VK_NULL_HANDLE;
		VkPipeline post_crt_pipeline = VK_NULL_HANDLE;
		std::vector<VkPipeline> material_pipelines;

		VkSampler sampler(TextureFilter filter) const;

		void create(DeviceResources& device_resources,
			const MaterialTable& materials, int max_run_sprites);
		VkPipeline create_post_pipeline(VkDevice device,
			VkRenderPass render_pass, const MaterialSource& source) const;
		void add_material_pipeline(VkDevice device, VkRenderPass render_pass,
			const MaterialSource& source);
		void destroy(VkDevice device);

	private:
		void create_post_resources(VkDevice device, VkRenderPass render_pass,
			const MaterialTable& materials);
	};
}
