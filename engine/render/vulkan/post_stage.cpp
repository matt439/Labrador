#include "engine/render/vulkan/backend.h"

#include "engine/render/renderer_checks.h"

#include <cstring>
#include <utility>
#include <vector>

namespace labrador
{
	void Renderer::Impl::draw_post(VkCommandBuffer commands,
		VkDeviceSize frame_offset)
	{
		DeviceResources::Frame& frame = this->device_resources.frame();
		const VkExtent2D extent = this->device_resources.colour_extent();
		const float width = static_cast<float>(extent.width);
		const float height = static_cast<float>(extent.height);

		// One material a chain until multi-pass chains exist
		// (docs/effects.md#13), so the chain's one effect is the pass.
		if (this->post_effects.empty())
		{
			return;
		}
		const PostEffect effect = this->post_effects.front();
		const PostValues& values = this->materials.has_selection()
			? this->materials.values()
			: this->post_values[static_cast<size_t>(effect)];
		// Every image here is stored top row first: no flip.
		const PostFrameConstants constants = pack_post_frame_constants(
			width, height, width, height, false, values);

		// A CRT WITH EVERY TERM OFF DRAWS IDENTITY IN ITS PLACE. The views
		// have already drawn into the scene, so the pass cannot be skipped,
		// and resampling through the CRT's arithmetic is not exact on every
		// device (docs/effects.md#7).
		VkPipeline material_pipeline = this->pipelines.post_identity_pipeline;
		if (this->materials.has_selection())
		{
			material_pipeline = this->pipelines.material_pipelines[
				static_cast<size_t>(this->materials.selected().index())];
		}
		else if (effective_post_effect(effect, values) == PostEffect::crt)
		{
			material_pipeline = this->pipelines.post_crt_pipeline;
		}

		std::memcpy(static_cast<unsigned char*>(frame.transforms.mapped) +
			frame_offset, &constants, sizeof(constants));

		vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_GRAPHICS,
			material_pipeline);

		// THE SAME NEGATIVE-HEIGHT VIEWPORT THE SPRITES USE, over the whole
		// output: the post vertex entry emits Direct3D-convention clip y
		// (docs/effects.md#5.4), and this is where every pass inverts it.
		VkViewport whole = {};
		whole.x = 0.0f;
		whole.y = height;
		whole.width = width;
		whole.height = -height;
		whole.minDepth = 0.0f;
		whole.maxDepth = 1.0f;
		vkCmdSetViewport(commands, 0, 1, &whole);

		VkRect2D scissor = {};
		scissor.offset = { 0, 0 };
		scissor.extent = extent;
		vkCmdSetScissor(commands, 0, 1, &scissor);

		VkDescriptorSet set = this->device_resources.allocate_descriptor_set(
			this->pipelines.post_set_layout);

		VkDescriptorBufferInfo frame_binding = {};
		frame_binding.buffer = frame.transforms.buffer;
		frame_binding.offset = frame_offset;
		frame_binding.range = sizeof(constants);

		VkDescriptorImageInfo scene_binding = {};
		scene_binding.imageView = this->device_resources.scene_view();
		scene_binding.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

		VkDescriptorImageInfo point_binding = {};
		point_binding.sampler = this->pipelines.point_sampler;

		VkDescriptorImageInfo linear_binding = {};
		linear_binding.sampler = this->pipelines.linear_sampler;

		VkWriteDescriptorSet writes[4] = {};
		writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		writes[0].dstSet = set;
		writes[0].dstBinding = post_frame_binding;
		writes[0].descriptorCount = 1;
		writes[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
		writes[0].pBufferInfo = &frame_binding;

		writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		writes[1].dstSet = set;
		writes[1].dstBinding = post_input_0_binding;
		writes[1].descriptorCount = 1;
		writes[1].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
		writes[1].pImageInfo = &scene_binding;

		writes[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		writes[2].dstSet = set;
		writes[2].dstBinding = post_point_sampler_binding;
		writes[2].descriptorCount = 1;
		writes[2].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
		writes[2].pImageInfo = &point_binding;

		writes[3].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		writes[3].dstSet = set;
		writes[3].dstBinding = post_linear_sampler_binding;
		writes[3].descriptorCount = 1;
		writes[3].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
		writes[3].pImageInfo = &linear_binding;

		vkUpdateDescriptorSets(this->device_resources.device(), 4, writes, 0,
			nullptr);

		vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_GRAPHICS,
			this->pipelines.post_pipeline_layout, 0, 1, &set, 0, nullptr);

		// One triangle from the vertex index alone; no vertex buffer.
		vkCmdDraw(commands, 3, 1, 0, 0);
	}

	// --- the post stage (docs/effects.md) ------------------------------------

	void Renderer::set_post_effects(std::span<const PostEffect> effects)
	{
		check_post_chain(effects, this->impl_->frame_begun);

		std::vector<PostEffect> next(effects.begin(), effects.end());
		this->impl_->device_resources.set_scene_target(!next.empty());
		this->impl_->post_effects = std::move(next);
		this->impl_->materials.clear_selection();
	}

	void Renderer::set_post_values(PostEffect effect, const PostValues& values)
	{
		check_post_values_for_builtin(this->impl_->materials.has_selection());
		check_post_values(this->impl_->post_effects, effect, values);
		this->impl_->post_values[static_cast<size_t>(effect)] = values;
	}

	MaterialHandle Renderer::add_material(const MaterialSource& source)
	{
		Impl& impl = *this->impl_;
		const MaterialHandle handle = impl.materials.add(source,
			MaterialKind::spirv,
			!impl.device_info.backend.empty(), impl.frame_begun);
		try
		{
			impl.pipelines.add_material_pipeline(
				impl.device_resources.device(),
				impl.device_resources.render_pass(),
				impl.materials.source(static_cast<size_t>(handle.index())));
		}
		catch (...)
		{
			impl.materials.remove_last();
			throw;
		}
		return handle;
	}

	void Renderer::set_post_material(MaterialHandle material)
	{
		Impl& impl = *this->impl_;
		std::vector<PostEffect> effects{ PostEffect::identity };
		const bool had_selection = impl.materials.has_selection();
		const MaterialHandle previous_selection =
			had_selection ? impl.materials.selected() : MaterialHandle();
		impl.materials.select(material, impl.frame_begun);
		try
		{
			impl.device_resources.set_scene_target(true);
		}
		catch (...)
		{
			if (had_selection)
			{
				impl.materials.select(previous_selection, false);
			}
			else
			{
				impl.materials.clear_selection();
			}
			throw;
		}
		impl.post_effects = std::move(effects);
	}

	void Renderer::set_post_values(MaterialHandle material,
		const PostValues& values)
	{
		this->impl_->materials.set_values(material, values);
	}

	void Renderer::begin_overlay()
	{
		Impl& impl = *this->impl_;
		check_begin_overlay(impl.frame_begun, impl.frame_submitted,
			impl.overlay_start, impl.view_count,
			static_cast<int>(impl.views.size()));
		const int overlay = impl.view_count;

		// EVERY VIEW FROM THE OVERLAY UP STARTS AFRESH, as on the other
		// backends, where one bound earlier this frame still holds the scene
		// target. Here a view records memory and submit() decides its pass by
		// index, so what this drops is any camera, filter or viewport a view
		// declared earlier in the frame and then dropped by a lowered count.
		const VkExtent2D extent = impl.device_resources.colour_extent();
		const int capacity = static_cast<int>(impl.views.size());
		for (int i = overlay; i < capacity; i++)
		{
			DrawList::View& view = *impl.views[static_cast<size_t>(i)];
			view.reset();
			view.viewport = Viewport(0.0f, 0.0f,
				static_cast<float>(extent.width),
				static_cast<float>(extent.height));
		}

		impl.overlay_start = overlay;
		this->set_view_count(overlay + 1);
	}
}
