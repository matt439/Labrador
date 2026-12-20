#include "engine/render/vulkan/pipelines.h"

#include "engine/render/sprite_geometry.h"
#include "engine/render/sprite_vertex.h"

// The shaders, as bytes this build compiled (cmake/compile_shaders.cmake) from
// engine/render/sprite.hlsl - the same source the two Direct3D backends
// compile, through a different compiler into a different intermediate. That
// file says why it is one file and not three, and compile_shaders.cmake says
// what reaching SPIR-V from HLSL cost and which of the two dxc.exe on a Windows
// developer's machine can do it.
#include "engine/render/vulkan/post_crt_pixel_shader.h"
#include "engine/render/vulkan/post_identity_pixel_shader.h"
#include "engine/render/vulkan/post_vertex_shader.h"
#include "engine/render/vulkan/sprite_pixel_shader.h"
#include "engine/render/vulkan/sprite_vertex_shader.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace labrador
{
	namespace
	{
		// A shader module from a byte array this build produced.
		//
		// COPIED INTO uint32_t RATHER THAN CAST TO IT. The generated header
		// declares an unsigned char array, whose alignment is one, and
		// VkShaderModuleCreateInfo::pCode is a const uint32_t* the loader may
		// read as words. It costs a few kilobytes twice at device creation and
		// removes the only place in this backend where a reinterpret_cast would
		// have been relying on a compiler's habits.
		VkShaderModule create_shader(VkDevice device,
			const unsigned char* bytes, size_t size, const char* what)
		{
			if (size == 0 || size % sizeof(uint32_t) != 0)
			{
				throw std::runtime_error(std::string(what) + " is " +
					std::to_string(size) + " bytes, which is not a whole "
					"number of SPIR-V words. The build did not produce what "
					"cmake/compile_shaders.cmake says it produces.");
			}

			std::vector<uint32_t> words(size / sizeof(uint32_t));
			std::memcpy(words.data(), bytes, size);

			VkShaderModuleCreateInfo description = {};
			description.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
			description.codeSize = size;
			description.pCode = words.data();

			VkShaderModule shader = VK_NULL_HANDLE;
			check_vk(vkCreateShaderModule(device, &description, nullptr,
				&shader), what);
			return shader;
		}

		VkPipeline build_graphics_pipeline(VkDevice device,
			VkRenderPass render_pass,
			VkPipelineLayout layout,
			VkShaderModule vertex_shader, const char* vertex_entry,
			VkShaderModule pixel_shader, const char* pixel_entry,
			const VkPipelineVertexInputStateCreateInfo& vertex_input,
			const VkPipelineColorBlendAttachmentState& blend,
			const char* error_message)
		{
			VkPipelineShaderStageCreateInfo stages[2] = {};
			stages[0].sType =
				VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
			stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
			stages[0].module = vertex_shader;
			stages[0].pName = vertex_entry;

			stages[1].sType =
				VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
			stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
			stages[1].module = pixel_shader;
			stages[1].pName = pixel_entry;

			VkPipelineInputAssemblyStateCreateInfo assembly = {};
			assembly.sType =
				VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
			assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

			// BOTH DYNAMIC, WHICH IS NOT A PREFERENCE. The seam lets a draw
			// list change its viewport mid-list and a frame fan out to several
			// panes, so a pipeline that baked one would need a pipeline per
			// pane.
			VkPipelineViewportStateCreateInfo viewport_state = {};
			viewport_state.sType =
				VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
			viewport_state.viewportCount = 1;
			viewport_state.scissorCount = 1;

			const VkDynamicState dynamic_states[] =
			{
				VK_DYNAMIC_STATE_VIEWPORT,
				VK_DYNAMIC_STATE_SCISSOR,
			};

			VkPipelineDynamicStateCreateInfo dynamic = {};
			dynamic.sType =
				VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
			dynamic.dynamicStateCount = 2;
			dynamic.pDynamicStates = dynamic_states;

			// NO CULLING. A sprite is a quad whose winding never changes: a
			// flip mirrors the texture coordinates and leaves the corners where
			// they were (sprite_geometry.cpp). It matters more here than
			// anywhere else, because the negative viewport height reverses the
			// winding as it reverses y.
			VkPipelineRasterizationStateCreateInfo rasteriser = {};
			rasteriser.sType =
				VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
			rasteriser.polygonMode = VK_POLYGON_MODE_FILL;
			rasteriser.cullMode = VK_CULL_MODE_NONE;
			rasteriser.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
			rasteriser.lineWidth = 1.0f;

			VkPipelineMultisampleStateCreateInfo multisample = {};
			multisample.sType =
				VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
			multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

			VkPipelineColorBlendStateCreateInfo blending = {};
			blending.sType =
				VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
			blending.attachmentCount = 1;
			blending.pAttachments = &blend;

			VkGraphicsPipelineCreateInfo description = {};
			description.sType =
				VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
			description.stageCount = 2;
			description.pStages = stages;
			description.pVertexInputState = &vertex_input;
			description.pInputAssemblyState = &assembly;
			description.pViewportState = &viewport_state;
			description.pRasterizationState = &rasteriser;
			description.pMultisampleState = &multisample;
			// No depth state at all, because there is no depth attachment for
			// one to apply to.
			description.pDepthStencilState = nullptr;
			description.pColorBlendState = &blending;
			description.pDynamicState = &dynamic;
			description.layout = layout;
			description.renderPass = render_pass;
			description.subpass = 0;

			VkPipeline made_pipeline = VK_NULL_HANDLE;
			const VkResult built = vkCreateGraphicsPipelines(device,
				VK_NULL_HANDLE, 1, &description, nullptr, &made_pipeline);
			vkDestroyShaderModule(device, vertex_shader, nullptr);
			vkDestroyShaderModule(device, pixel_shader, nullptr);
			if (built != VK_SUCCESS && made_pipeline != VK_NULL_HANDLE)
			{
				vkDestroyPipeline(device, made_pipeline, nullptr);
			}
			check_vk(built, error_message);
			return made_pipeline;
		}
	}

	VkSampler VulkanPipelines::sampler(TextureFilter filter) const
	{
		return filter == TextureFilter::linear
			? this->linear_sampler
			: this->point_sampler;
	}

	void VulkanPipelines::create(DeviceResources& device_resources,
		const MaterialTable& materials, int max_run_sprites)
	{
		VkDevice device = device_resources.device();
		VkRenderPass render_pass = device_resources.render_pass();

		// --- The descriptor set layout ---------------------------------------
		//
		// THREE BINDINGS IN ONE SET, AND THE NUMBERS ARE THE BUILD'S RATHER
		// THAN THIS FILE'S. HLSL has a register space per resource kind, so
		// sprite.hlsl's b0, t0 and s0 would all arrive at set 0, binding 0 -
		// three resources in one slot and a layout that cannot be written. The
		// shifts that spread them to 0, 1 and 2 are dxc flags in
		// cmake/compile_shaders.cmake, which is where that argument lives; what
		// is here is the other end of it.
		//
		// AND THE TRANSFORM IS A UNIFORM BUFFER WHERE D3D12 HAS ROOT CONSTANTS.
		// Push constants are this API's root constants and are what four floats
		// want - but reaching them from HLSL needs a [[vk::push_constant]]
		// annotation on the cbuffer, which is an edit to a file two other
		// backends compile. sprite.hlsl says a backend owns "the profile and
		// how it binds b0" and that neither difference reaches the shader; a
		// push constant would be the first one that did. So the binding pays a
		// uniform buffer and the shared source stays shared.
		VkDescriptorSetLayoutBinding bindings[3] = {};
		bindings[0].binding = 0;
		bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
		bindings[0].descriptorCount = 1;
		bindings[0].stageFlags = VK_SHADER_STAGE_VERTEX_BIT;

		bindings[1].binding = 1;
		bindings[1].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
		bindings[1].descriptorCount = 1;
		bindings[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

		bindings[2].binding = 2;
		bindings[2].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
		bindings[2].descriptorCount = 1;
		bindings[2].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

		VkDescriptorSetLayoutCreateInfo set_description = {};
		set_description.sType =
			VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
		set_description.bindingCount = 3;
		set_description.pBindings = bindings;

		VkDescriptorSetLayout made_set_layout = VK_NULL_HANDLE;
		check_vk(vkCreateDescriptorSetLayout(device, &set_description, nullptr,
			&made_set_layout),
			"The sprite descriptor set layout could not be created");
		this->set_layout = made_set_layout;

		VkPipelineLayoutCreateInfo layout_description = {};
		layout_description.sType =
			VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
		layout_description.setLayoutCount = 1;
		layout_description.pSetLayouts = &this->set_layout;

		VkPipelineLayout made_pipeline_layout = VK_NULL_HANDLE;
		check_vk(vkCreatePipelineLayout(device, &layout_description, nullptr,
			&made_pipeline_layout),
			"The sprite pipeline layout could not be created");
		this->pipeline_layout = made_pipeline_layout;

		// --- The pipeline ----------------------------------------------------
		VkShaderModule vertex_shader = create_shader(device,
			sprite_vertex_shader, sizeof(sprite_vertex_shader),
			"The sprite vertex shader could not be created");
		VkShaderModule pixel_shader = VK_NULL_HANDLE;
		try
		{
			pixel_shader = create_shader(device,
				sprite_pixel_shader, sizeof(sprite_pixel_shader),
				"The sprite pixel shader could not be created");
		}
		catch (...)
		{
			vkDestroyShaderModule(device, vertex_shader, nullptr);
			throw;
		}

		VkVertexInputBindingDescription binding = {};
		binding.binding = 0;
		binding.stride = static_cast<uint32_t>(sizeof(SpriteVertex));
		binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

		// The three fields of SpriteVertex, located by offsetof rather than by
		// position, which is why sprite_vertex.h is free to declare them in any
		// order it likes. The locations are the shader's, assigned by dxc in
		// the order the HLSL struct declares its semantics.
		VkVertexInputAttributeDescription attributes[3] = {};
		attributes[0].location = 0;
		attributes[0].binding = 0;
		attributes[0].format = VK_FORMAT_R32G32_SFLOAT;
		attributes[0].offset =
			static_cast<uint32_t>(offsetof(SpriteVertex, position));

		attributes[1].location = 1;
		attributes[1].binding = 0;
		attributes[1].format = VK_FORMAT_R32G32B32A32_SFLOAT;
		attributes[1].offset =
			static_cast<uint32_t>(offsetof(SpriteVertex, colour));

		attributes[2].location = 2;
		attributes[2].binding = 0;
		attributes[2].format = VK_FORMAT_R32G32_SFLOAT;
		attributes[2].offset =
			static_cast<uint32_t>(offsetof(SpriteVertex, texcoord));

		VkPipelineVertexInputStateCreateInfo vertex_input = {};
		vertex_input.sType =
			VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
		vertex_input.vertexBindingDescriptionCount = 1;
		vertex_input.pVertexBindingDescriptions = &binding;
		vertex_input.vertexAttributeDescriptionCount = 3;
		vertex_input.pVertexAttributeDescriptions = attributes;

		// PREMULTIPLIED ALPHA: the source factor is ONE and not SRC_ALPHA.
		// RenderPixelTests calls this the term most likely to be got wrong,
		// because both answers look plausible and every opaque sprite renders
		// identically either way.
		VkPipelineColorBlendAttachmentState blend = {};
		blend.blendEnable = VK_TRUE;
		blend.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
		blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
		blend.colorBlendOp = VK_BLEND_OP_ADD;
		blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
		blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
		blend.alphaBlendOp = VK_BLEND_OP_ADD;
		blend.colorWriteMask = VK_COLOR_COMPONENT_R_BIT |
			VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT |
			VK_COLOR_COMPONENT_A_BIT;

		this->pipeline = build_graphics_pipeline(device, render_pass,
			this->pipeline_layout, vertex_shader, "vertex_main",
			pixel_shader, "pixel_main", vertex_input, blend,
			"The sprite pipeline could not be created");

		// --- The samplers ----------------------------------------------------
		//
		// Clamped, so a source rectangle at the edge of an atlas cannot bleed
		// the far side of it into a sprite - which is what a sheet is full of.
		//
		// LEVEL ZERO, ALWAYS, and maxLod is where this backend says it: a
		// minified draw samples level zero however many levels the texture
		// carries, under either filter. renderer.h decides that beside
		// set_filter and says why it is the seam's decision and not a
		// backend's.
		VkSamplerCreateInfo sampler_description = {};
		sampler_description.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
		sampler_description.addressModeU =
			VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
		sampler_description.addressModeV =
			VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
		sampler_description.addressModeW =
			VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
		sampler_description.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
		sampler_description.minLod = 0.0f;
		sampler_description.maxLod = 0.0f;
		sampler_description.maxAnisotropy = 1.0f;
		sampler_description.borderColor =
			VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;

		sampler_description.magFilter = VK_FILTER_NEAREST;
		sampler_description.minFilter = VK_FILTER_NEAREST;
		VkSampler made_point_sampler = VK_NULL_HANDLE;
		check_vk(vkCreateSampler(device, &sampler_description, nullptr,
			&made_point_sampler),
			"The point sampler could not be created");
		this->point_sampler = made_point_sampler;

		sampler_description.magFilter = VK_FILTER_LINEAR;
		sampler_description.minFilter = VK_FILTER_LINEAR;
		VkSampler made_linear_sampler = VK_NULL_HANDLE;
		check_vk(vkCreateSampler(device, &sampler_description, nullptr,
			&made_linear_sampler),
			"The linear sampler could not be created");
		this->linear_sampler = made_linear_sampler;

		// --- The index buffer -------------------------------------------------
		//
		// The same two triangles per sprite for every sprite there will ever
		// be, so it is filled once and never touched again.
		const std::vector<unsigned short> index_data =
			quad_indices(max_run_sprites);

		const VkDeviceSize index_bytes =
			static_cast<VkDeviceSize>(index_data.size()) *
			sizeof(unsigned short);

		this->indices = create_vulkan_buffer(device_resources.owner(),
			index_bytes,
			VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
			VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, "The sprite index buffer");

		const ScopedVulkanBuffer staging(device_resources.shared_device(),
			index_bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
			VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
			"The sprite index buffer's staging copy");

		std::memcpy(staging.buffer().mapped, index_data.data(),
			static_cast<size_t>(index_bytes));

		VkCommandBuffer upload = device_resources.begin_upload();

		VkBufferCopy copy = {};
		copy.size = index_bytes;
		vkCmdCopyBuffer(upload, staging.buffer().buffer, this->indices.buffer,
			1, &copy);

		// TRANSFER_WRITE -> INDEX_READ: a host wait is not an availability
		// operation for a later queue access.
		VkBufferMemoryBarrier to_index = {};
		to_index.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
		to_index.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
		to_index.dstAccessMask = VK_ACCESS_INDEX_READ_BIT;
		to_index.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		to_index.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		to_index.buffer = this->indices.buffer;
		to_index.offset = 0;
		to_index.size = VK_WHOLE_SIZE;

		vkCmdPipelineBarrier(upload, VK_PIPELINE_STAGE_TRANSFER_BIT,
			VK_PIPELINE_STAGE_VERTEX_INPUT_BIT, 0, 0, nullptr, 1,
			&to_index, 0, nullptr);

		try
		{
			device_resources.end_upload(upload);
		}
		catch (...)
		{
			std::ignore = device_resources.try_wait_for_gpu();
			throw;
		}

		this->create_post_resources(device, render_pass, materials);
	}

	void VulkanPipelines::create_post_resources(VkDevice device,
		VkRenderPass render_pass, const MaterialTable& materials)
	{
		// THE FRAME'S REGISTERS, NOT A MATERIAL'S. post_frame.hlsli declares
		// every one, so this layout serves every material.
		VkDescriptorSetLayoutBinding bindings[4] = {};
		bindings[0].binding = post_frame_binding;
		bindings[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
		bindings[0].descriptorCount = 1;
		bindings[0].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

		bindings[1].binding = post_input_0_binding;
		bindings[1].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
		bindings[1].descriptorCount = 1;
		bindings[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

		bindings[2].binding = post_point_sampler_binding;
		bindings[2].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
		bindings[2].descriptorCount = 1;
		bindings[2].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

		bindings[3].binding = post_linear_sampler_binding;
		bindings[3].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
		bindings[3].descriptorCount = 1;
		bindings[3].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

		VkDescriptorSetLayoutCreateInfo set_description = {};
		set_description.sType =
			VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
		set_description.bindingCount = 4;
		set_description.pBindings = bindings;

		VkDescriptorSetLayout made_set_layout = VK_NULL_HANDLE;
		check_vk(vkCreateDescriptorSetLayout(device, &set_description, nullptr,
			&made_set_layout),
			"The post descriptor set layout could not be created");
		this->post_set_layout = made_set_layout;

		VkPipelineLayoutCreateInfo layout_description = {};
		layout_description.sType =
			VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
		layout_description.setLayoutCount = 1;
		layout_description.pSetLayouts = &this->post_set_layout;

		VkPipelineLayout made_pipeline_layout = VK_NULL_HANDLE;
		check_vk(vkCreatePipelineLayout(device, &layout_description, nullptr,
			&made_pipeline_layout),
			"The post pipeline layout could not be created");
		this->post_pipeline_layout = made_pipeline_layout;

		this->post_identity_pipeline = this->create_post_pipeline(device,
			render_pass, {
				MaterialKind::spirv,
				{ post_identity_bytecode, sizeof(post_identity_bytecode) },
				"identity" });
		this->post_crt_pipeline = this->create_post_pipeline(device,
			render_pass, {
				MaterialKind::spirv,
				{ post_crt_bytecode, sizeof(post_crt_bytecode) }, "CRT" });
		this->material_pipelines.reserve(materials.size());
		for (size_t i = 0; i < materials.size(); ++i)
		{
			this->material_pipelines.push_back(
				this->create_post_pipeline(device, render_pass,
					materials.source(i)));
		}
	}

	VkPipeline VulkanPipelines::create_post_pipeline(VkDevice device,
		VkRenderPass render_pass, const MaterialSource& source) const
	{
		const std::string shader_error = "The post material '" +
			std::string(source.name) + "' shader could not be created";
		const std::string pipeline_error = "The post material '" +
			std::string(source.name) + "' pipeline could not be created";
		VkShaderModule vertex_shader = create_shader(device,
			post_vertex_bytecode, sizeof(post_vertex_bytecode),
			"The post vertex shader could not be created");
		VkShaderModule pixel_shader = VK_NULL_HANDLE;
		try
		{
			pixel_shader = create_shader(device, source.bytes.data(),
				source.bytes.size(), shader_error.c_str());
		}
		catch (...)
		{
			vkDestroyShaderModule(device, vertex_shader, nullptr);
			throw;
		}

		// NO VERTEX INPUT: the triangle comes from the vertex index alone.
		VkPipelineVertexInputStateCreateInfo vertex_input = {};
		vertex_input.sType =
			VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

		// A FULL-SCREEN PASS REPLACES; only draw lists blend
		// (docs/effects.md#5.3).
		VkPipelineColorBlendAttachmentState blend = {};
		blend.blendEnable = VK_FALSE;
		blend.colorWriteMask = VK_COLOR_COMPONENT_R_BIT |
			VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT |
			VK_COLOR_COMPONENT_A_BIT;

		return build_graphics_pipeline(device, render_pass,
			this->post_pipeline_layout, vertex_shader, "post_vertex_main",
			pixel_shader, "post_pixel_main", vertex_input, blend,
			pipeline_error.c_str());
	}

	void VulkanPipelines::add_material_pipeline(VkDevice device,
		VkRenderPass render_pass, const MaterialSource& source)
	{
		VkPipeline made = this->create_post_pipeline(device, render_pass,
			source);
		try
		{
			this->material_pipelines.push_back(made);
		}
		catch (...)
		{
			vkDestroyPipeline(device, made, nullptr);
			throw;
		}
	}

	void VulkanPipelines::destroy(VkDevice device)
	{
		if (device == VK_NULL_HANDLE)
		{
			this->indices = VulkanBuffer{};
			this->pipeline = VK_NULL_HANDLE;
			this->pipeline_layout = VK_NULL_HANDLE;
			this->set_layout = VK_NULL_HANDLE;
			this->point_sampler = VK_NULL_HANDLE;
			this->linear_sampler = VK_NULL_HANDLE;
			this->post_identity_pipeline = VK_NULL_HANDLE;
			this->post_crt_pipeline = VK_NULL_HANDLE;
			this->post_pipeline_layout = VK_NULL_HANDLE;
			this->post_set_layout = VK_NULL_HANDLE;
			this->material_pipelines.clear();
			return;
		}

		destroy_vulkan_buffer(device, this->indices);

		if (this->pipeline != VK_NULL_HANDLE)
		{
			vkDestroyPipeline(device, this->pipeline, nullptr);
			this->pipeline = VK_NULL_HANDLE;
		}
		if (this->pipeline_layout != VK_NULL_HANDLE)
		{
			vkDestroyPipelineLayout(device, this->pipeline_layout, nullptr);
			this->pipeline_layout = VK_NULL_HANDLE;
		}
		if (this->set_layout != VK_NULL_HANDLE)
		{
			vkDestroyDescriptorSetLayout(device, this->set_layout, nullptr);
			this->set_layout = VK_NULL_HANDLE;
		}
		if (this->point_sampler != VK_NULL_HANDLE)
		{
			vkDestroySampler(device, this->point_sampler, nullptr);
			this->point_sampler = VK_NULL_HANDLE;
		}
		if (this->linear_sampler != VK_NULL_HANDLE)
		{
			vkDestroySampler(device, this->linear_sampler, nullptr);
			this->linear_sampler = VK_NULL_HANDLE;
		}
		if (this->post_identity_pipeline != VK_NULL_HANDLE)
		{
			vkDestroyPipeline(device, this->post_identity_pipeline, nullptr);
			this->post_identity_pipeline = VK_NULL_HANDLE;
		}
		if (this->post_crt_pipeline != VK_NULL_HANDLE)
		{
			vkDestroyPipeline(device, this->post_crt_pipeline, nullptr);
			this->post_crt_pipeline = VK_NULL_HANDLE;
		}
		for (const VkPipeline material_pipeline : this->material_pipelines)
		{
			vkDestroyPipeline(device, material_pipeline, nullptr);
		}
		this->material_pipelines.clear();
		if (this->post_pipeline_layout != VK_NULL_HANDLE)
		{
			vkDestroyPipelineLayout(device, this->post_pipeline_layout,
				nullptr);
			this->post_pipeline_layout = VK_NULL_HANDLE;
		}
		if (this->post_set_layout != VK_NULL_HANDLE)
		{
			vkDestroyDescriptorSetLayout(device, this->post_set_layout,
				nullptr);
			this->post_set_layout = VK_NULL_HANDLE;
		}
	}
}
