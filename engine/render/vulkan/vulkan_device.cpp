#include "engine/render/vulkan/vulkan_device.h"

#include <stdexcept>
#include <string>
#include <utility>

namespace labrador
{
	namespace
	{
		// The stage and the access a barrier out of this layout has to name.
		// Kept as one pair of functions rather than written at each barrier,
		// because a barrier whose source mask does not match the layout it is
		// leaving is the class of mistake that produces a frame that is right
		// on one driver and torn on another.
		VkPipelineStageFlags stage_of(VkImageLayout layout)
		{
			switch (layout)
			{
			case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
				return VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
			case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
			case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
				return VK_PIPELINE_STAGE_TRANSFER_BIT;
			case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
				return VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
			case VK_IMAGE_LAYOUT_UNDEFINED:
			default:
				return VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
			}
		}

		VkAccessFlags access_of(VkImageLayout layout)
		{
			switch (layout)
			{
			case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
				// READ AS WELL AS WRITE, because the blend equation reads what
				// is already there - the destination factor is
				// ONE_MINUS_SRC_ALPHA and not zero, which is a term
				// RenderPixelTests pins by name.
				return VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
					VK_ACCESS_COLOR_ATTACHMENT_READ_BIT;
			case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
				return VK_ACCESS_TRANSFER_READ_BIT;
			case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
				return VK_ACCESS_TRANSFER_WRITE_BIT;
			case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
				return VK_ACCESS_SHADER_READ_BIT;
			case VK_IMAGE_LAYOUT_UNDEFINED:
			default:
				return 0;
			}
		}
	}

	VkImageMemoryBarrier vulkan_image_barrier(VkImage image,
		VkImageLayout from, VkImageLayout to)
	{
		VkImageMemoryBarrier barrier = {};
		barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
		barrier.srcAccessMask = access_of(from);
		barrier.dstAccessMask = access_of(to);
		barrier.oldLayout = from;
		barrier.newLayout = to;
		barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		barrier.image = image;
		barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		barrier.subresourceRange.baseMipLevel = 0;
		barrier.subresourceRange.levelCount = VK_REMAINING_MIP_LEVELS;
		barrier.subresourceRange.baseArrayLayer = 0;
		barrier.subresourceRange.layerCount = VK_REMAINING_ARRAY_LAYERS;
		return barrier;
	}

	void transition_image(VkCommandBuffer commands, VkImage image,
		VkImageLayout old_layout, VkImageLayout new_layout)
	{
		const VkImageMemoryBarrier barrier =
			vulkan_image_barrier(image, old_layout, new_layout);
		vkCmdPipelineBarrier(commands, stage_of(old_layout),
			stage_of(new_layout), 0, 0, nullptr, 0, nullptr, 1, &barrier);
	}

	void destroy_vulkan_image_target(VkDevice device, VulkanImageTarget& target)
	{
		if (device == VK_NULL_HANDLE)
		{
			target = {};
			return;
		}
		if (target.framebuffer != VK_NULL_HANDLE)
		{
			vkDestroyFramebuffer(device, target.framebuffer, nullptr);
		}
		if (target.view != VK_NULL_HANDLE)
		{
			vkDestroyImageView(device, target.view, nullptr);
		}
		if (target.image != VK_NULL_HANDLE)
		{
			vkDestroyImage(device, target.image, nullptr);
		}
		if (target.memory != VK_NULL_HANDLE)
		{
			vkFreeMemory(device, target.memory, nullptr);
		}
		target = {};
	}

	VulkanImageTarget create_vulkan_image_target(const VulkanDevice& owner,
		VkRenderPass render_pass, VkFormat format, VkExtent2D extent,
		VkImageUsageFlags usage, const char* what)
	{
		VkDevice device = owner.device;
		const std::string name(what);
		VulkanImageTarget target;

		try
		{
			VkImageCreateInfo description = {};
			description.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
			description.imageType = VK_IMAGE_TYPE_2D;
			description.format = format;
			description.extent = { extent.width, extent.height, 1 };
			description.mipLevels = 1;
			description.arrayLayers = 1;
			description.samples = VK_SAMPLE_COUNT_1_BIT;
			description.tiling = VK_IMAGE_TILING_OPTIMAL;
			description.usage = usage;
			description.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
			description.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

			VkImage image = VK_NULL_HANDLE;
			check_vk(vkCreateImage(device, &description, nullptr, &image),
				(name + " could not be created").c_str());
			target.image = image;

			VkMemoryRequirements requirements = {};
			vkGetImageMemoryRequirements(device, target.image, &requirements);

			VkMemoryAllocateInfo allocation = {};
			allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
			allocation.allocationSize = requirements.size;
			allocation.memoryTypeIndex = owner.memory_type(
				requirements.memoryTypeBits,
				VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, what);

			VkDeviceMemory memory = VK_NULL_HANDLE;
			check_vk(vkAllocateMemory(device, &allocation, nullptr, &memory),
				(name + "'s memory could not be allocated").c_str());
			target.memory = memory;
			check_vk(vkBindImageMemory(device, target.image, target.memory, 0),
				(name + "'s memory could not be bound").c_str());

			VkImageViewCreateInfo view = {};
			view.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
			view.image = target.image;
			view.viewType = VK_IMAGE_VIEW_TYPE_2D;
			view.format = format;
			view.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
			view.subresourceRange.levelCount = 1;
			view.subresourceRange.layerCount = 1;

			VkImageView image_view = VK_NULL_HANDLE;
			check_vk(vkCreateImageView(device, &view, nullptr, &image_view),
				(name + "'s view could not be created").c_str());
			target.view = image_view;

			VkFramebufferCreateInfo framebuffer = {};
			framebuffer.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
			framebuffer.renderPass = render_pass;
			framebuffer.attachmentCount = 1;
			framebuffer.pAttachments = &target.view;
			framebuffer.width = extent.width;
			framebuffer.height = extent.height;
			framebuffer.layers = 1;

			VkFramebuffer made_framebuffer = VK_NULL_HANDLE;
			check_vk(vkCreateFramebuffer(device, &framebuffer, nullptr,
				&made_framebuffer),
				(name + "'s framebuffer could not be created").c_str());
			target.framebuffer = made_framebuffer;
		}
		catch (...)
		{
			destroy_vulkan_image_target(device, target);
			throw;
		}

		return target;
	}

	std::string vk_result_name(VkResult result)
	{
		switch (result)
		{
		case VK_SUCCESS:                        return "VK_SUCCESS";
		case VK_NOT_READY:                      return "VK_NOT_READY";
		case VK_TIMEOUT:                        return "VK_TIMEOUT";
		case VK_INCOMPLETE:                     return "VK_INCOMPLETE";
		case VK_SUBOPTIMAL_KHR:                 return "VK_SUBOPTIMAL_KHR";
		case VK_ERROR_OUT_OF_HOST_MEMORY:
			return "VK_ERROR_OUT_OF_HOST_MEMORY";
		case VK_ERROR_OUT_OF_DEVICE_MEMORY:
			return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
		case VK_ERROR_INITIALIZATION_FAILED:
			return "VK_ERROR_INITIALIZATION_FAILED";
		case VK_ERROR_DEVICE_LOST:              return "VK_ERROR_DEVICE_LOST";
		case VK_ERROR_MEMORY_MAP_FAILED:
			return "VK_ERROR_MEMORY_MAP_FAILED";
		case VK_ERROR_LAYER_NOT_PRESENT:
			return "VK_ERROR_LAYER_NOT_PRESENT";
		case VK_ERROR_EXTENSION_NOT_PRESENT:
			return "VK_ERROR_EXTENSION_NOT_PRESENT";
		case VK_ERROR_FEATURE_NOT_PRESENT:
			return "VK_ERROR_FEATURE_NOT_PRESENT";
		case VK_ERROR_INCOMPATIBLE_DRIVER:
			return "VK_ERROR_INCOMPATIBLE_DRIVER";
		case VK_ERROR_FORMAT_NOT_SUPPORTED:
			return "VK_ERROR_FORMAT_NOT_SUPPORTED";
		case VK_ERROR_OUT_OF_POOL_MEMORY:
			return "VK_ERROR_OUT_OF_POOL_MEMORY";
		case VK_ERROR_SURFACE_LOST_KHR:
			return "VK_ERROR_SURFACE_LOST_KHR";
		case VK_ERROR_OUT_OF_DATE_KHR:          return "VK_ERROR_OUT_OF_DATE_KHR";
		default:
			return "VkResult " + std::to_string(static_cast<int>(result));
		}
	}

	// EVERY CREATE IN THIS BACKEND WRITES INTO A LOCAL, and the local is
	// published to a member or a cleanup record only after this has seen
	// VK_SUCCESS. The spec leaves a failed command's outputs undefined, and
	// every destroy path here treats a non-null handle as owned.
	void check_vk(VkResult result, const char* what)
	{
		if (result == VK_SUCCESS)
		{
			return;
		}

		throw std::runtime_error(
			std::string(what) + " (" + vk_result_name(result) + ").");
	}

	// --- VulkanDevice --------------------------------------------------------

	VulkanDevice::~VulkanDevice()
	{
		// IN THIS ORDER AND NOT THE DECLARATION ORDER, which is why this is
		// written out rather than left to the compiler: a VkDevice is destroyed
		// with the instance that made it still alive, and a debug messenger is
		// an instance object that has to go before the instance it reports for.
		//
		// Completion belongs to DeviceResources and its coordinating callers.
		// Textures and read-back operations can retain this generation after
		// DeviceResources releases it. Dropping the last shared owner only
		// frees handles; it does not perform another wait.
		if (this->device != VK_NULL_HANDLE)
		{
			vkDestroyDevice(this->device, nullptr);
			this->device = VK_NULL_HANDLE;
		}

		if (this->messenger != VK_NULL_HANDLE)
		{
			PFN_vkDestroyDebugUtilsMessengerEXT destroy =
				reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
					vkGetInstanceProcAddr(this->instance,
						"vkDestroyDebugUtilsMessengerEXT"));
			if (destroy != nullptr)
			{
				destroy(this->instance, this->messenger, nullptr);
			}
			this->messenger = VK_NULL_HANDLE;
		}

		if (this->instance != VK_NULL_HANDLE)
		{
			vkDestroyInstance(this->instance, nullptr);
			this->instance = VK_NULL_HANDLE;
		}
	}

	uint32_t VulkanDevice::memory_type(uint32_t allowed,
		VkMemoryPropertyFlags wanted, const char* what) const
	{
		for (uint32_t i = 0; i < this->memory_properties.memoryTypeCount; i++)
		{
			const bool allowed_here = (allowed & (1u << i)) != 0u;
			const VkMemoryPropertyFlags flags =
				this->memory_properties.memoryTypes[i].propertyFlags;

			if (allowed_here && (flags & wanted) == wanted)
			{
				return i;
			}
		}

		throw std::runtime_error(std::string(what) + " needs memory this "
			"device does not have a type for. Vulkan makes the heaps a caller's "
			"business, so this is where 'the device will not take it' is said "
			"rather than an allocation failing with a number.");
	}

	// --- VulkanBuffer --------------------------------------------------------

	VulkanBuffer create_vulkan_buffer(const VulkanDevice& owner,
		VkDeviceSize bytes, VkBufferUsageFlags usage,
		VkMemoryPropertyFlags memory, const char* what)
	{
		VulkanBuffer result;
		result.bytes = bytes;

		VkBufferCreateInfo description = {};
		description.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
		description.size = bytes;
		description.usage = usage;
		description.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

		VkBuffer created = VK_NULL_HANDLE;
		check_vk(vkCreateBuffer(owner.device, &description, nullptr,
			&created), what);
		result.buffer = created;

		// The buffer is owned here until every allocation/bind/map succeeds.
		// Keep that ownership through memory_type() and check_vk() exceptions.
		try
		{
			VkMemoryRequirements requirements = {};
			vkGetBufferMemoryRequirements(owner.device, result.buffer,
				&requirements);

			VkMemoryAllocateInfo allocation = {};
			allocation.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
			allocation.allocationSize = requirements.size;
			allocation.memoryTypeIndex = owner.memory_type(
				requirements.memoryTypeBits, memory, what);

			// A failed API output is not an owned allocation or mapping. Publish
			// each to the cleanup record only after its call reports success.
			VkDeviceMemory allocated = VK_NULL_HANDLE;
			check_vk(vkAllocateMemory(owner.device, &allocation, nullptr,
				&allocated), what);
			result.memory = allocated;

			check_vk(vkBindBufferMemory(owner.device, result.buffer, result.memory,
				0), what);

			// MAPPED ONCE AND NEVER UNMAPPED, for the host-visible ones. That is
			// the documented way to write from the CPU in this API; a map per
			// frame would be a call per frame to say the same thing.
			if ((memory & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) != 0u)
			{
				void* mapped = nullptr;
				check_vk(vkMapMemory(owner.device, result.memory, 0, VK_WHOLE_SIZE,
					0, &mapped), what);
				result.mapped = mapped;
			}
		}
		catch (...)
		{
			destroy_vulkan_buffer(owner.device, result);
			throw;
		}

		return result;
	}

	void destroy_vulkan_buffer(VkDevice device, VulkanBuffer& buffer)
	{
		if (device == VK_NULL_HANDLE)
		{
			buffer = VulkanBuffer{};
			return;
		}

		if (buffer.mapped != nullptr)
		{
			vkUnmapMemory(device, buffer.memory);
			buffer.mapped = nullptr;
		}
		if (buffer.buffer != VK_NULL_HANDLE)
		{
			vkDestroyBuffer(device, buffer.buffer, nullptr);
			buffer.buffer = VK_NULL_HANDLE;
		}
		if (buffer.memory != VK_NULL_HANDLE)
		{
			vkFreeMemory(device, buffer.memory, nullptr);
			buffer.memory = VK_NULL_HANDLE;
		}
		buffer.bytes = 0;
	}

	ScopedVulkanBuffer::ScopedVulkanBuffer(
		std::shared_ptr<VulkanDevice> owner, VkDeviceSize bytes,
		VkBufferUsageFlags usage, VkMemoryPropertyFlags memory,
		const char* what)
		: owner_(std::move(owner)),
		buffer_(create_vulkan_buffer(*this->owner_, bytes, usage, memory,
			what))
	{
	}

	ScopedVulkanBuffer::~ScopedVulkanBuffer()
	{
		// Before the shared owner goes, which may be the last one and take
		// the device with it.
		destroy_vulkan_buffer(this->owner_->device, this->buffer_);
	}
}
