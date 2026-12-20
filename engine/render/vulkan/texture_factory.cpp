#include "engine/render/resource_factory.h"

#include "engine/render/render_resources.h"
#include "engine/render/renderer.h"
#include "engine/render/renderer_checks.h"
#include "engine/render/texture_data.h"
#include "engine/render/texture_format.h"
#include "engine/render/vulkan/backend.h"

#include <cstring>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace labrador
{
	namespace
	{
		// Read fresh on every call rather than held, for the reason the other
		// backends' copies of this function give: a cached device is a caller
		// obligation nobody stated, and asking is one member read on the load
		// path.
		VkDevice device_of(const Renderer& renderer)
		{
			return renderer.impl()->device_resources.device();
		}

		// The engine's format vocabulary, into this API's.
		//
		// TWO REASONS TO REFUSE A FORMAT, BOTH NAMED HERE: the block-compressed
		// formats require a device feature, and b4g4r4a4 needs a conversion.
		//
		// The block-compressed three are a DEVICE FEATURE. Vulkan makes BC
		// optional - it is universal on desktop and absent from most mobile
		// GPUs, which is the whole of engine/render/texture_format.h's warning
		// about a second backend and the reason docs/port/android.md puts an
		// ETC2 reader on the spine before this one ever runs on a phone. The
		// answer worth having is the one that names the feature and says how
		// much of the content it is, not a texture that fails to create.
		//
		// b4g4r4a4_unorm is a BIT ORDER, and this is the second backend to
		// refuse it: gl/texture_factory.cpp throws on it unconditionally, and
		// both Direct3D backends take it, one of them only if the device says
		// it can. DXGI_FORMAT_B4G4R4A4_UNORM puts blue in the low nibble,
		// which is Vulkan's VK_FORMAT_A4R4G4B4_UNORM_PACK16 read the other way
		// up - a format that arrived in 1.3, is optional there, and is not what
		// VK_FORMAT_B4G4R4A4_UNORM_PACK16 means. texture_format.h has the
		// format only because MakeSpriteFont offers it, so the honest thing is
		// to say so rather than to write a swizzle nothing exercises. The GL
		// backend's copy of this refusal makes the same argument.
		VkFormat to_vk_format(TextureFormat format, bool block_compression,
			const std::string& name)
		{
			switch (format)
			{
			case TextureFormat::r8g8b8a8_unorm:
				return VK_FORMAT_R8G8B8A8_UNORM;
			case TextureFormat::b8g8r8a8_unorm:
				return VK_FORMAT_B8G8R8A8_UNORM;
			case TextureFormat::bc1_unorm:
			case TextureFormat::bc2_unorm:
			case TextureFormat::bc3_unorm:
				break;
			case TextureFormat::b4g4r4a4_unorm:
			default:
				throw std::runtime_error("Texture '" + name + "' is " +
					format_name(format) + ", and this backend does not upload "
					"it. Vulkan's nearest packing puts the channels in a "
					"different order, so it is a conversion rather than a "
					"constant and is not written until something needs it.");
			}

			if (!block_compression)
			{
				throw std::runtime_error("Texture '" + name + "' is block "
					"compressed and this Vulkan device has no "
					"textureCompressionBC. Desktop drivers all provide it; most "
					"mobile GPUs do not. Block-compressed .dds is the common "
					"form for art and every font atlas is one, so a device "
					"without it has no text and, for most content, no art.");
			}

			switch (format)
			{
			case TextureFormat::bc1_unorm:
				return VK_FORMAT_BC1_RGBA_UNORM_BLOCK;
			case TextureFormat::bc2_unorm:
				return VK_FORMAT_BC2_UNORM_BLOCK;
			case TextureFormat::bc3_unorm:
			default:
				return VK_FORMAT_BC3_UNORM_BLOCK;
			}
		}
	}

	// The whole of this backend's share of loading content. As on D3D12, this
	// API has no initial-data parameter, and nothing here owns anything - the
	// image, its memory and the staging buffer are three handles this file
	// has to put back on every path that can throw.
	//
	// WHAT A TEXTURE COSTS HERE. An image in device-local memory, an allocation
	// to bind to it because this API never pairs the two, a staging buffer in
	// memory the CPU can write, a copy per mip level recorded onto a command
	// buffer, two barriers that say when the copy may start and when it has
	// finished, and a wait - because the staging buffer is a local and the GPU
	// has to be done reading it before it goes. D3D11 takes an array of
	// D3D11_SUBRESOURCE_DATA and is done; GL takes the bytes; this and D3D12
	// do the work themselves.
	//
	// A FULL STALL PER TEXTURE, AND THAT IS THE RIGHT ANSWER HERE RATHER THAN A
	// SHORTCUT. Loading is a synchronous, blocking path on all five
	// (resource_factory.h says why it reads its file that way); only this one
	// and the D3D12 one wait on a GPU inside it. It runs at load and never on
	// the frame path, and the alternative - keeping every staging buffer alive
	// until some later timeline value - is a pool and a lifetime rule for a
	// path that reads files off a disk.
	void add_texture_asset(const Renderer& renderer,
		RenderResources& resources,
		const std::string& name,
		const TextureData& texture)
	{
		// BEFORE ANYTHING ELSE, because the ordering is a rule of the seam
		// (resource_factory.h) and the honest failure is a named throw rather
		// than a null dereference inside the loader.
		if (device_of(renderer) == nullptr)
		{
			throw std::runtime_error("Texture '" + name + "' was loaded before "
				"create_device made a device.");
		}

		check_texture_dimension_limit(name, texture.width, texture.height,
			renderer.texture_dimension_limit());
		check_texture_data(name, texture);

		Renderer::Impl& impl = *renderer.impl();
		DeviceResources& device_resources = impl.device_resources;
		const VulkanDevice& owner = device_resources.owner();
		VkDevice device = owner.device;

		const VkFormat format = to_vk_format(texture.format,
			owner.block_compression, name);

		const uint32_t levels = static_cast<uint32_t>(texture.levels.size());

		VkImageCreateInfo description = {};
		description.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
		description.imageType = VK_IMAGE_TYPE_2D;
		description.format = format;
		description.extent = { static_cast<uint32_t>(texture.width),
			static_cast<uint32_t>(texture.height), 1 };
		description.mipLevels = levels;
		description.arrayLayers = 1;
		description.samples = VK_SAMPLE_COUNT_1_BIT;
		description.tiling = VK_IMAGE_TILING_OPTIMAL;
		description.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT |
			VK_IMAGE_USAGE_SAMPLED_BIT;
		description.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
		description.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

		// ASKED BEFORE IT IS MADE, WHICH IS THE ONE THING THIS API OFFERS THAT
		// THE OTHER FOUR DO NOT. vkGetPhysicalDeviceImageFormatProperties
		// answers "would this image be legal" without creating anything, so a
		// format or a size the device will not take is a sentence naming both
		// rather than a creation failure carrying a number.
		VkImageFormatProperties limits = {};
		const VkResult supported = vkGetPhysicalDeviceImageFormatProperties(
			owner.physical_device, format, description.imageType,
			description.tiling, description.usage, 0, &limits);
		if (supported != VK_SUCCESS)
		{
			throw std::runtime_error("Texture '" + name + "' is " +
				format_name(texture.format) + " at " +
				std::to_string(texture.width) + "x" +
				std::to_string(texture.height) +
				", which this device will not take (" +
				vk_result_name(supported) + ").");
		}
		if (levels > limits.maxMipLevels)
		{
			throw std::runtime_error("Texture '" + name + "' has " +
				std::to_string(levels) + " mip levels, and this device takes "
				"at most " + std::to_string(limits.maxMipLevels) + " for " +
				format_name(texture.format) + ".");
		}
		if (description.extent.width == 0 || description.extent.height == 0 ||
			description.extent.width > limits.maxExtent.width ||
			description.extent.height > limits.maxExtent.height ||
			description.extent.depth > limits.maxExtent.depth)
		{
			throw std::runtime_error("Texture '" + name + "' at " +
				std::to_string(texture.width) + "x" + std::to_string(texture.height) +
				" exceeds this device's image extent limit of " +
				std::to_string(limits.maxExtent.width) + "x" +
				std::to_string(limits.maxExtent.height) + "x" +
				std::to_string(limits.maxExtent.depth) + ".");
		}

		VkImage image = VK_NULL_HANDLE;
		check_vk(vkCreateImage(device, &description, nullptr, &image),
			"A texture image could not be created");

		VkMemoryRequirements requirements = {};
		vkGetImageMemoryRequirements(device, image, &requirements);

		VkMemoryAllocateInfo allocation = {};
		allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
		allocation.allocationSize = requirements.size;

		VkDeviceMemory memory = VK_NULL_HANDLE;
		VkImageView view = VK_NULL_HANDLE;

		// DECLARED OUT HERE SO IT OUTLIVES THE catch BELOW, whose wait has to
		// finish before a buffer an upload may still be reading is released.
		// It releases itself, at the end of the upload or at this function's
		// exit, whichever comes first.
		std::optional<ScopedVulkanBuffer> staging;
		std::unique_ptr<VulkanTexture> owned_texture;

		// FROM HERE THE IMAGE IS OWNED BY NOBODY UNTIL THE LAST LINE, so every
		// failure between the two has to put it back. There is no ComPtr in
		// this API and no destructor to lean on: the VulkanTexture that will
		// own all three is not constructed until every one of them exists.
		try
		{
			allocation.memoryTypeIndex = owner.memory_type(
				requirements.memoryTypeBits,
				VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
				"A texture image");

			VkDeviceMemory allocated = VK_NULL_HANDLE;
			check_vk(vkAllocateMemory(device, &allocation, nullptr, &allocated),
				"A texture image's memory could not be allocated");
			memory = allocated;
			check_vk(vkBindImageMemory(device, image, memory, 0),
				"A texture image's memory could not be bound");

			// The staging copy, which is the engine's own bytes unchanged.
			// TextureData packs every level contiguously and says what each
			// one's offset is, so this is one memcpy and a copy region per
			// level rather than a row walk - which is where this backend is
			// cheaper than the D3D12 one, whose runtime pads every row to 256
			// bytes and has to be asked to what.
			staging.emplace(device_resources.shared_device(),
				static_cast<VkDeviceSize>(texture.pixels.size()),
				VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
				VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
				VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
				"A texture's staging copy");

			std::memcpy(staging->buffer().mapped, texture.pixels.data(),
				texture.pixels.size());

			constexpr size_t stack_copy_capacity = 16;
			VkBufferImageCopy stack_copies[stack_copy_capacity] = {};
			std::vector<VkBufferImageCopy> heap_copies;
			VkBufferImageCopy* copy_ptr = stack_copies;
			if (texture.levels.size() > stack_copy_capacity)
			{
				heap_copies.resize(texture.levels.size());
				copy_ptr = heap_copies.data();
			}
			for (size_t i = 0; i < texture.levels.size(); i++)
			{
				const TextureLevel& level = texture.levels[i];

				VkBufferImageCopy copy = {};
				copy.bufferOffset = static_cast<VkDeviceSize>(level.offset);

				// ZERO MEANS "AS WIDE AS THE IMAGE", and that is exactly what
				// both of this engine's readers produce - tightly packed rows,
				// which for a block-compressed level is rows of 4x4 blocks
				// (texture_data.h). Stating the row length instead would mean
				// converting the engine's stride, which is in bytes, into
				// texels, which for a compressed format is a division by a
				// block size this file would then have to know.
				copy.bufferRowLength = 0;
				copy.bufferImageHeight = 0;
				copy.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
				copy.imageSubresource.mipLevel = static_cast<uint32_t>(i);
				copy.imageSubresource.layerCount = 1;
				copy.imageExtent = { static_cast<uint32_t>(level.width),
					static_cast<uint32_t>(level.height), 1 };

				copy_ptr[i] = copy;
			}

			VkCommandBuffer commands = device_resources.begin_upload();

			VkImageMemoryBarrier to_destination = {};
			to_destination.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
			to_destination.srcAccessMask = 0;
			to_destination.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
			to_destination.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
			to_destination.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
			to_destination.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			to_destination.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			to_destination.image = image;
			to_destination.subresourceRange.aspectMask =
				VK_IMAGE_ASPECT_COLOR_BIT;
			to_destination.subresourceRange.levelCount = levels;
			to_destination.subresourceRange.layerCount = 1;

			vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
				VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1,
				&to_destination);

			vkCmdCopyBufferToImage(commands, staging->buffer().buffer, image,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
				static_cast<uint32_t>(texture.levels.size()), copy_ptr);

			VkImageMemoryBarrier to_shader = to_destination;
			to_shader.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
			to_shader.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
			to_shader.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
			to_shader.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

			vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT,
				VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0,
				nullptr, 1, &to_shader);

			// Ends, submits and waits, which is what the staging buffer's
			// lifetime demands.
			device_resources.end_upload(commands);
			staging.reset();

			VkImageViewCreateInfo view_description = {};
			view_description.sType =
				VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
			view_description.image = image;
			view_description.viewType = VK_IMAGE_VIEW_TYPE_2D;
			view_description.format = format;
			view_description.subresourceRange.aspectMask =
				VK_IMAGE_ASPECT_COLOR_BIT;
			view_description.subresourceRange.levelCount = levels;
			view_description.subresourceRange.layerCount = 1;

			VkImageView made_view = VK_NULL_HANDLE;
			check_vk(vkCreateImageView(device, &view_description, nullptr,
				&made_view), "A texture's image view could not be created");
			view = made_view;

			// Keep raw-handle cleanup active until allocation gives the wrapper
			// ownership. Nothing after this handoff in the try may throw.
			owned_texture = std::make_unique<VulkanTexture>(
				device_resources.shared_device(), image, memory, view,
				texture.width, texture.height);
		}
		catch (...)
		{
			// FIRST, BECAUSE THE UPLOAD MAY STILL BE RUNNING. The only thing
			// that establishes the copy into this image has finished is
			// end_upload's post-submit wait, and that wait is itself a throwing
			// call - so the path that gets here is exactly the path where it
			// may not have completed. Freeing an image a submitted batch is
			// copying into is undefined behaviour this API has no diagnostic
			// for. It answers rather than throws for the reason
			// device_resources.h gives on try_wait_for_gpu: a throw out of a
			// handler that is already unwinding replaces the real failure with
			// a worse-reported one (T6).
			// The staging copy goes after this wait too: it is released when
			// the exception leaves this function.
			std::ignore = device_resources.try_wait_for_gpu();

			if (view != VK_NULL_HANDLE)
			{
				vkDestroyImageView(device, view, nullptr);
			}
			if (memory != VK_NULL_HANDLE)
			{
				vkFreeMemory(device, memory, nullptr);
			}
			vkDestroyImage(device, image, nullptr);

			// AND NOTHING WENT IN THE TABLE, which is a term
			// renderer_seam_tests.cpp asserts: "a backend that threw after
			// putting a half-built resource in the table would leave the
			// loader's next resolve answering with it."
			throw;
		}

		// EVERY LEVEL IS IN THE VIEW AND ONLY LEVEL ZERO IS EVER SAMPLED, which
		// is the same pair of facts the other backends state: a chain is read
		// and uploaded and never sampled from, because renderer.h settles that
		// beside set_filter and the samplers in renderer.cpp cap maxLod at
		// zero.
		//
		// ADDED LAST, so the table only ever holds a texture that exists. A
		// name that already has one is replaced and the old one destroyed by
		// Registry::add - which on this backend costs exactly the image it
		// frees, there being no descriptor slot to give back
		// (render_resources.cpp says why that absence is the interesting
		// difference from the D3D12 file).
		resources.impl()->add_texture(name, std::move(owned_texture));
		resources.forget_render_target_named(name);
	}

	TextureHandle add_render_target(const Renderer& renderer,
		RenderResources& resources,
		const std::string& name,
		int width,
		int height)
	{
		Renderer::Impl& impl = *renderer.impl();
		check_render_target_request(name, width, height,
			device_of(renderer) != VK_NULL_HANDLE, impl.frame_begun,
			renderer.texture_dimension_limit());

		DeviceResources& device_resources = impl.device_resources;
		const VulkanDevice& owner = device_resources.owner();
		VkDevice device = owner.device;

		VkPhysicalDeviceProperties properties = {};
		vkGetPhysicalDeviceProperties(owner.physical_device, &properties);
		if (static_cast<uint32_t>(width) > properties.limits.maxFramebufferWidth ||
			static_cast<uint32_t>(height) > properties.limits.maxFramebufferHeight)
		{
			throw std::runtime_error("Render target '" + name + "' at " +
				std::to_string(width) + "x" + std::to_string(height) +
				" exceeds the device's framebuffer dimension limit.");
		}

		const VkImageUsageFlags usage =
			VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
			VK_IMAGE_USAGE_SAMPLED_BIT |
			VK_IMAGE_USAGE_TRANSFER_DST_BIT;
		VkImageFormatProperties format_properties = {};
		check_vk(vkGetPhysicalDeviceImageFormatProperties(
				owner.physical_device, VK_FORMAT_B8G8R8A8_UNORM,
				VK_IMAGE_TYPE_2D, VK_IMAGE_TILING_OPTIMAL, usage, 0,
				&format_properties),
			"The render target image format is not supported");
		if (static_cast<uint32_t>(width) > format_properties.maxExtent.width ||
			static_cast<uint32_t>(height) > format_properties.maxExtent.height)
		{
			throw std::runtime_error("Render target '" + name + "' at " +
				std::to_string(width) + "x" + std::to_string(height) +
				" exceeds the format's maximum image extent.");
		}

		VkImageCreateInfo description = {};
		description.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
		description.imageType = VK_IMAGE_TYPE_2D;
		description.format = VK_FORMAT_B8G8R8A8_UNORM;
		description.extent = { static_cast<uint32_t>(width),
			static_cast<uint32_t>(height), 1 };
		description.mipLevels = 1;
		description.arrayLayers = 1;
		description.samples = VK_SAMPLE_COUNT_1_BIT;
		description.tiling = VK_IMAGE_TILING_OPTIMAL;
		description.usage = usage;
		description.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
		description.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

		VkImage image = VK_NULL_HANDLE;
		check_vk(vkCreateImage(device, &description, nullptr, &image),
			"A render target image could not be created");

		VkMemoryRequirements requirements = {};
		vkGetImageMemoryRequirements(device, image, &requirements);

		VkMemoryAllocateInfo allocation = {};
		allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
		allocation.allocationSize = requirements.size;

		VkDeviceMemory memory = VK_NULL_HANDLE;
		VkImageView view = VK_NULL_HANDLE;
		VkFramebuffer framebuffer = VK_NULL_HANDLE;
		std::unique_ptr<VulkanTexture> owned_texture;

		try
		{
			allocation.memoryTypeIndex = owner.memory_type(
				requirements.memoryTypeBits,
				VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
				"A render target image");
			VkDeviceMemory created_memory = VK_NULL_HANDLE;
			check_vk(vkAllocateMemory(device, &allocation, nullptr,
					&created_memory),
				"Render target image memory could not be allocated");
			memory = created_memory;
			check_vk(vkBindImageMemory(device, image, memory, 0),
				"Render target image memory could not be bound");

			VkImageViewCreateInfo view_info = {};
			view_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
			view_info.image = image;
			view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
			view_info.format = VK_FORMAT_B8G8R8A8_UNORM;
			view_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
			view_info.subresourceRange.levelCount = 1;
			view_info.subresourceRange.layerCount = 1;
			VkImageView created_view = VK_NULL_HANDLE;
			check_vk(vkCreateImageView(device, &view_info, nullptr,
					&created_view),
				"A render target image view could not be created");
			view = created_view;

			VkFramebufferCreateInfo fb_info = {};
			fb_info.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
			fb_info.renderPass = device_resources.render_pass();
			fb_info.attachmentCount = 1;
			fb_info.pAttachments = &view;
			fb_info.width = static_cast<uint32_t>(width);
			fb_info.height = static_cast<uint32_t>(height);
			fb_info.layers = 1;
			VkFramebuffer created_framebuffer = VK_NULL_HANDLE;
			check_vk(vkCreateFramebuffer(device, &fb_info, nullptr,
					&created_framebuffer),
				"A render target framebuffer could not be created");
			framebuffer = created_framebuffer;

			// Clear to transparent black and transition to SHADER_READ_ONLY_OPTIMAL
			// so the target is immediately safe to sample or render into.
			VkCommandBuffer commands = device_resources.begin_upload();

			VkImageMemoryBarrier to_clear = {};
			to_clear.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
			to_clear.srcAccessMask = 0;
			to_clear.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
			to_clear.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
			to_clear.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
			to_clear.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			to_clear.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
			to_clear.image = image;
			to_clear.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
			to_clear.subresourceRange.levelCount = 1;
			to_clear.subresourceRange.layerCount = 1;
			vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
				VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1,
				&to_clear);

			const VkClearColorValue transparent = { { 0.0f, 0.0f, 0.0f, 0.0f } };
			vkCmdClearColorImage(commands, image,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &transparent, 1,
				&to_clear.subresourceRange);

			VkImageMemoryBarrier to_shader = to_clear;
			to_shader.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
			to_shader.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
			to_shader.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
			to_shader.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT,
				VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0,
				nullptr, 1, &to_shader);

			device_resources.end_upload(commands);

			owned_texture = std::make_unique<VulkanTexture>(
				device_resources.shared_device(), image, memory, view,
				width, height, framebuffer);
		}
		catch (...)
		{
			std::ignore = device_resources.try_wait_for_gpu();
			if (framebuffer != VK_NULL_HANDLE)
			{
				vkDestroyFramebuffer(device, framebuffer, nullptr);
			}
			if (view != VK_NULL_HANDLE)
			{
				vkDestroyImageView(device, view, nullptr);
			}
			vkDestroyImage(device, image, nullptr);
			if (memory != VK_NULL_HANDLE)
			{
				vkFreeMemory(device, memory, nullptr);
			}
			throw;
		}

		resources.impl()->add_texture(name, std::move(owned_texture));
		const TextureHandle handle = resources.resolve_texture(name);
		resources.record_render_target(name, handle, width, height);
		return handle;
	}
}
