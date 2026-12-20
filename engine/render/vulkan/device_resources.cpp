#include "engine/render/vulkan/device_resources.h"

#include "engine/core/diagnostic.h"
#include "engine/render/device_unavailable.h"

#if defined(LABRADOR_WINDOW_SDL3)
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_vulkan.h>
#endif

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace labrador
{
	namespace
	{
		[[noreturn]] void refuse_device_requirement(bool startup,
			const std::string& message)
		{
			if (startup)
			{
				throw RenderDeviceUnavailable(message);
			}
			throw std::runtime_error(message);
		}

		// THE FLOOR, AND IT IS THE HIGHEST OF THE FIVE.
		//
		// engine/render/d3d11/device_resources.cpp puts this engine's floor at
		// feature level 10.0, the D3D12 one at 11_0 and Windows 10, and the GL
		// one at 3.3 core - 2010 hardware. This is Vulkan 1.2, which is 2020,
		// and the reason is one feature rather than a wish: a timeline
		// semaphore. That is what makes this backend's synchronisation the same
		// three rules D3D12's is, in the same shapes, instead of a lattice of
		// binary semaphores and fences that says the same thing in more places
		// (device_resources.h says so at length).
		//
		// IT IS NOT WHERE THE PLATFORM ARGUMENT LIVES, AND IT IS THE ONE NUMBER
		// THAT DECIDES WHICH PHONES THIS BACKEND CAN RUN ON. docs/port/
		// android.md wants this backend for Android, Linux and - through
		// MoltenVK - the Apple platforms. MoltenVK reports 1.2 and a desktop
		// driver has since 2020, so both of those clear it. ANDROID IS WHERE
		// THIS COSTS SOMETHING: Android 10 (2019) shipped 1.1, and 1.2 arrives
		// with the Android 12/13-era drivers, so a phone from 2019 does NOT
		// clear this floor - select_physical_device below refuses it by name
		// and says which version it found. That is a deliberate price rather
		// than an oversight, and the alternative is spelt out so that whoever
		// pays it knows what they are buying: binary semaphores and fences say
		// the same thing as a timeline in three objects and two rules, and the
		// whole of this file's synchronisation would stop being D3D12's
		// transliterated. If the tier a port targets turns out to include those
		// devices, that is the work - not a smaller edit here.
		const uint32_t min_api_version = VK_API_VERSION_1_2;

		// How many descriptor sets one pool holds. A set is one run - one
		// texture, one filter, one viewport - and a frame that wants more takes
		// another pool and keeps it. Sixty-four is a guess at the common case
		// and is not load-bearing in either direction: too small costs one
		// allocation on the first frame that needs it, too large costs a few
		// kilobytes that are never touched.
		const uint32_t sets_per_pool = 64;

		// The most samplers one set takes: the post frame's point and linear
		// samplers (engine/render/post_frame.hlsli). A sprite run takes one.
		const uint32_t samplers_per_set = 2;

		// A surface's currentExtent width when the surface leaves the size to
		// the swapchain rather than following the window.
		const uint32_t extent_chosen_by_swapchain = UINT32_MAX;

		// What the swapchain must be able to be the destination of, because the
		// frame is blitted into it rather than drawn into it.
		const VkImageUsageFlags swapchain_usage =
			VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
			VK_IMAGE_USAGE_TRANSFER_DST_BIT;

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

		VkImageMemoryBarrier image_barrier(VkImage image, VkImageLayout from,
			VkImageLayout to)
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
	}

	void transition_image(VkCommandBuffer commands, VkImage image,
		VkImageLayout old_layout, VkImageLayout new_layout)
	{
		const VkImageMemoryBarrier barrier =
			image_barrier(image, old_layout, new_layout);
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

	namespace
	{
#if !defined(NDEBUG)
		// The validation layers' own words, forwarded without allocation.
		//
		// Direct3D's debug layer says what is wrong through a message queue
		// the D3D12 file asks to break on; Vulkan's says it through a
		// callback, and it checks strictly more - every barrier, every
		// layout, every descriptor a draw names - because the API has no
		// runtime to check them for you. A backend written against a silent
		// validation layer is a backend nobody has checked.
		VKAPI_ATTR VkBool32 VKAPI_CALL report(
			VkDebugUtilsMessageSeverityFlagBitsEXT severity,
			VkDebugUtilsMessageTypeFlagsEXT type,
			const VkDebugUtilsMessengerCallbackDataEXT* data,
			void* user)
		{
			std::ignore = severity;
			std::ignore = type;
			std::ignore = user;

			if (data != nullptr && data->pMessage != nullptr)
			{
				report_diagnostic(data->pMessage);
			}

			// FALSE, ALWAYS. Returning true aborts the call that raised the
			// message, which is documented as being for layer development
			// rather than for applications.
			return VK_FALSE;
		}

		bool layer_available(const char* name)
		{
			uint32_t count = 0;
			if (vkEnumerateInstanceLayerProperties(&count, nullptr) !=
				VK_SUCCESS)
			{
				return false;
			}

			std::vector<VkLayerProperties> layers(count);
			if (vkEnumerateInstanceLayerProperties(&count, layers.data()) !=
				VK_SUCCESS)
			{
				return false;
			}

			for (const VkLayerProperties& layer : layers)
			{
				if (std::string(layer.layerName) == name)
				{
					return true;
				}
			}
			return false;
		}
#endif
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
			// the documented way to write from the CPU in this API and it is what
			// the D3D12 backend's upload-heap pages do; a map per frame would be a
			// call per frame to say the same thing.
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

	// --- DeviceResources -----------------------------------------------------

	DeviceResources::DeviceResources()
	{

	}

	DeviceResources::~DeviceResources()
	{
		// ONE OF THE DESTRUCTORS IN engine/render/ THAT HAS TO SYNCHRONISE WITH
		// A GPU, and the reason is the one this whole file exists for. Nothing
		// here may be freed while the GPU is still reading it, and this API
		// tracks none of that for you.
		//
		// AND IT ANSWERS RATHER THAN THROWS. This destructor is implicitly
		// noexcept, so a throw out of the wait would be std::terminate on an
		// ordinary exit and the wait it was raised from would not have happened
		// either way. T6: teardown stays silent.
		//
		// ONE WAIT, FOR THE WHOLE DEVICE. vkDeviceWaitIdle covers everything
		// the timeline wait would, and work outside the timeline too, so a
		// timeline wait before it would add nothing.
		if (this->owner_ && this->owner_->device != VK_NULL_HANDLE)
		{
			std::ignore = vkDeviceWaitIdle(this->owner_->device);
		}

		this->destroy_device_objects();
	}

	void DeviceResources::destroy_device_objects()
	{
		this->destroy_swapchain();
		this->destroy_colour_target();
		this->destroy_frames();

		if (this->owner_)
		{
			VkDevice device = this->owner_->device;

			if (this->render_pass_ != VK_NULL_HANDLE)
			{
				vkDestroyRenderPass(device, this->render_pass_, nullptr);
				this->render_pass_ = VK_NULL_HANDLE;
			}
			if (this->output_render_pass_ != VK_NULL_HANDLE)
			{
				vkDestroyRenderPass(device, this->output_render_pass_,
					nullptr);
				this->output_render_pass_ = VK_NULL_HANDLE;
			}
			if (this->upload_pool_ != VK_NULL_HANDLE)
			{
				vkDestroyCommandPool(device, this->upload_pool_, nullptr);
				this->upload_pool_ = VK_NULL_HANDLE;
			}
			if (this->timeline_ != VK_NULL_HANDLE)
			{
				vkDestroySemaphore(device, this->timeline_, nullptr);
				this->timeline_ = VK_NULL_HANDLE;
			}
			if (this->surface_ != VK_NULL_HANDLE)
			{
				// Before the instance, which the shared owner destroys - and
				// this object is still holding a reference to it, which is what
				// makes that ordering true rather than lucky.
				vkDestroySurfaceKHR(this->owner_->instance, this->surface_,
					nullptr);
				this->surface_ = VK_NULL_HANDLE;
			}
		}

		// Released rather than destroyed: anything still holding one of these -
		// a texture whose owner has not got round to dropping it - keeps the
		// old device alive until it does, which is exactly the guarantee COM
		// gives the D3D12 backend for free.
		this->owner_.reset();
	}

	void DeviceResources::teardown_device()
	{
		if (this->owner_ && this->owner_->device != VK_NULL_HANDLE)
		{
			std::ignore = this->try_wait_for_gpu();
		}
		this->destroy_device_objects();
		this->recording_ = false;
		this->submitted_ = false;
	}

	void DeviceResources::set_window(void* window, int width, int height)
	{
		this->window_ = window;
		this->output_size_ = Vector2I(width, height);
	}

	void DeviceResources::create_instance(bool startup)
	{
		VkApplicationInfo application = {};
		application.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
		application.pApplicationName = "Labrador";
		application.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
		application.pEngineName = "Labrador";
		application.engineVersion = VK_MAKE_VERSION(1, 0, 0);
		application.apiVersion = min_api_version;

		std::vector<const char*> extensions;
#if defined(LABRADOR_WINDOW_SDL3)
		Uint32 sdl_extension_count = 0u;
		const char* const* const sdl_extensions =
			SDL_Vulkan_GetInstanceExtensions(&sdl_extension_count);
		if (sdl_extensions == nullptr || sdl_extension_count == 0u)
		{
			refuse_device_requirement(startup,
				std::string("SDL_Vulkan_GetInstanceExtensions failed: ") +
				SDL_GetError());
		}
		for (Uint32 i = 0u; i < sdl_extension_count; ++i)
		{
			extensions.push_back(sdl_extensions[i]);
		}
#else
		extensions.push_back(VK_KHR_SURFACE_EXTENSION_NAME);
		extensions.push_back(VK_KHR_WIN32_SURFACE_EXTENSION_NAME);
#endif

		bool portability_enumeration = false;
		uint32_t available_ext_count = 0u;
		if (vkEnumerateInstanceExtensionProperties(nullptr,
				&available_ext_count, nullptr) == VK_SUCCESS &&
			available_ext_count > 0u)
		{
			std::vector<VkExtensionProperties> available_exts(available_ext_count);
			if (vkEnumerateInstanceExtensionProperties(nullptr,
					&available_ext_count, available_exts.data()) == VK_SUCCESS)
			{
				for (const VkExtensionProperties& ext : available_exts)
				{
					if (std::strcmp(ext.extensionName,
						VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME) == 0)
					{
						portability_enumeration = true;
						break;
					}
				}
			}
		}
		if (portability_enumeration)
		{
			extensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
		}

		std::vector<const char*> layers;

#if !defined(NDEBUG)
		VkDebugUtilsMessengerCreateInfoEXT messenger = {};
		messenger.sType =
			VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
		messenger.messageSeverity =
			VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
			VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
		messenger.messageType =
			VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
			VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
			VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
		messenger.pfnUserCallback = report;

		// The validation layers are an optional install (they ship with the
		// Vulkan SDK), so this asks and carries on - the same shape the D3D12
		// file's debug-layer probe has, and for the same reason: a machine
		// without them is the normal case for a shipped build and is not a
		// reason to refuse to run.
		const bool validation =
			layer_available("VK_LAYER_KHRONOS_validation");
		if (validation)
		{
			layers.push_back("VK_LAYER_KHRONOS_validation");
			extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
		}
		else
		{
			report_diagnostic(
				"WARNING: Vulkan validation layers are not available\n");
		}
#endif

		VkInstanceCreateInfo description = {};
		description.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
		if (portability_enumeration)
		{
			description.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
		}
		description.pApplicationInfo = &application;
		description.enabledExtensionCount =
			static_cast<uint32_t>(extensions.size());
		description.ppEnabledExtensionNames = extensions.data();
		description.enabledLayerCount = static_cast<uint32_t>(layers.size());
		description.ppEnabledLayerNames = layers.data();

#if !defined(NDEBUG)
		// pNext covers only instance creation/destruction; the persistent
		// messenger covers calls between them. report borrows no owner data,
		// so the final texture can release the instance after this renderer.
		if (validation)
			description.pNext = &messenger;
#endif

		VkInstance instance = VK_NULL_HANDLE;
		const VkResult created = vkCreateInstance(&description, nullptr,
			&instance);
		if (created == VK_ERROR_EXTENSION_NOT_PRESENT ||
			created == VK_ERROR_INCOMPATIBLE_DRIVER)
		{
			refuse_device_requirement(startup,
				std::string("The Vulkan instance could not be created (") +
				vk_result_name(created) + ").");
		}
		check_vk(created, "The Vulkan instance could not be created");
		this->owner_->instance = instance;

#if !defined(NDEBUG)
		if (validation)
		{
			PFN_vkCreateDebugUtilsMessengerEXT create =
				reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
					vkGetInstanceProcAddr(this->owner_->instance,
						"vkCreateDebugUtilsMessengerEXT"));

			// Optional, so a refusal is not an error: validation still
			// reports through the instance's own pNext messenger. Only a
			// messenger that was made is kept for ~VulkanDevice to destroy.
			if (create != nullptr)
			{
				VkDebugUtilsMessengerEXT made = VK_NULL_HANDLE;
				if (create(this->owner_->instance, &messenger, nullptr,
					&made) == VK_SUCCESS)
				{
					this->owner_->messenger = made;
				}
			}
		}
#endif
	}

	void DeviceResources::select_physical_device(bool startup)
	{
		uint32_t count = 0;
		check_vk(vkEnumeratePhysicalDevices(this->owner_->instance, &count,
			nullptr), "The Vulkan devices on this machine could not be listed");

		if (count == 0)
		{
			// THE FAILURE A GPU-LESS BUILD MACHINE SEES, NAMED (T6). Direct3D
			// has WARP in the box and falls back to it; Vulkan's software
			// implementations - lavapipe, SwiftShader - are installed rather
			// than shipped, which is why .github/workflows/ci.yml points the
			// loader at the SwiftShader Chrome carries.
			refuse_device_requirement(startup, "This machine has a Vulkan loader but no "
				"Vulkan device. There is no in-box software implementation the "
				"way Direct3D has WARP; a GPU driver or an installed software "
				"ICD (lavapipe, SwiftShader) is what provides one.");
		}

		std::vector<VkPhysicalDevice> devices(count);
		check_vk(vkEnumeratePhysicalDevices(this->owner_->instance, &count,
			devices.data()),
			"The Vulkan devices on this machine could not be listed");

		// Prefer a discrete GPU among candidates passing the checks below.
		// Other device types, including CPU implementations, share a priority;
		// the first candidate at each priority wins ties.
		int best_score = -1;
		VkResult presentation_error = VK_SUCCESS;
		std::string refusals;

		for (VkPhysicalDevice candidate : devices)
		{
			VkPhysicalDeviceProperties properties = {};
			vkGetPhysicalDeviceProperties(candidate, &properties);

			if (properties.apiVersion < min_api_version)
			{
				refusals += std::string("\n  ") + properties.deviceName +
					": Vulkan " +
					std::to_string(VK_VERSION_MAJOR(properties.apiVersion)) +
					"." +
					std::to_string(VK_VERSION_MINOR(properties.apiVersion)) +
					", and this backend needs 1.2 for timeline semaphores.";
				continue;
			}

			// A queue family that can draw and can present to this surface.
			// They are the same family on every desktop driver and are not
			// required to be, so this asks rather than assumes.
			uint32_t families = 0;
			vkGetPhysicalDeviceQueueFamilyProperties(candidate, &families,
				nullptr);
			std::vector<VkQueueFamilyProperties> family_properties(families);
			vkGetPhysicalDeviceQueueFamilyProperties(candidate, &families,
				family_properties.data());

			uint32_t chosen_family = families;
			for (uint32_t i = 0; i < families; i++)
			{
				if ((family_properties[i].queueFlags &
					VK_QUEUE_GRAPHICS_BIT) == 0u)
				{
					continue;
				}

				VkBool32 presents = VK_FALSE;
				const VkResult queried = vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i,
					this->surface_, &presents);
				if (queried != VK_SUCCESS)
				{
					if (presentation_error == VK_SUCCESS)
					{
						presentation_error = queried;
					}
					continue;
				}
				if (presents != VK_TRUE)
				{
					continue;
				}

				chosen_family = i;
				break;
			}

			if (chosen_family == families)
			{
				refusals += std::string("\n  ") + properties.deviceName +
					": no queue family both draws and presents to this window.";
				continue;
			}

			VkPhysicalDeviceVulkan12Features twelve = {};
			twelve.sType =
				VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;

			VkPhysicalDeviceFeatures2 features = {};
			features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
			features.pNext = &twelve;
			vkGetPhysicalDeviceFeatures2(candidate, &features);

			if (twelve.timelineSemaphore != VK_TRUE)
			{
				refusals += std::string("\n  ") + properties.deviceName +
					": no timelineSemaphore, which is core in 1.2 and is what "
					"this backend's frame pacing is written against.";
				continue;
			}

			uint32_t ext_count = 0u;
			bool has_swapchain = false;
			bool has_portability_subset = false;
			if (vkEnumerateDeviceExtensionProperties(candidate, nullptr,
					&ext_count, nullptr) == VK_SUCCESS && ext_count > 0u)
			{
				std::vector<VkExtensionProperties> device_exts(ext_count);
				if (vkEnumerateDeviceExtensionProperties(candidate, nullptr,
						&ext_count, device_exts.data()) == VK_SUCCESS)
				{
					for (const VkExtensionProperties& ext : device_exts)
					{
						if (std::strcmp(ext.extensionName,
							VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0)
						{
							has_swapchain = true;
						}
						else if (std::strcmp(ext.extensionName,
							"VK_KHR_portability_subset") == 0)
						{
							has_portability_subset = true;
						}
					}
				}
			}
			if (!has_swapchain)
			{
				refusals += std::string("\n  ") + properties.deviceName +
					": missing required VK_KHR_swapchain extension.";
				continue;
			}

			const int score = properties.deviceType ==
				VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 2 : 1;
			if (score <= best_score)
			{
				continue;
			}

			best_score = score;
			this->owner_->physical_device = candidate;
			this->owner_->queue_family = chosen_family;
			this->owner_->block_compression =
				features.features.textureCompressionBC == VK_TRUE;
			this->owner_->portability_subset = has_portability_subset;
			this->owner_->uniform_alignment = std::max<VkDeviceSize>(
				properties.limits.minUniformBufferOffsetAlignment,
				sizeof(float) * 4);
		}

		if (this->owner_->physical_device == VK_NULL_HANDLE)
		{
			check_vk(presentation_error,
				"The Vulkan device's presentation support could not be queried");
			refuse_device_requirement(startup, "No Vulkan device on this machine can run "
				"this backend:" + refusals);
		}

		vkGetPhysicalDeviceMemoryProperties(this->owner_->physical_device,
			&this->owner_->memory_properties);
	}

	void DeviceResources::create_logical_device()
	{
		const float priority = 1.0f;

		// ONE QUEUE, AND THE SEAM IS WHY. The parallelism axis is views and a
		// view's recording is memory (backend.h), so nothing here ever submits
		// from two threads - which means a second queue would be a second thing
		// to synchronise for no work it could do in parallel (T1).
		VkDeviceQueueCreateInfo queue = {};
		queue.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
		queue.queueFamilyIndex = this->owner_->queue_family;
		queue.queueCount = 1;
		queue.pQueuePriorities = &priority;

		std::vector<const char*> extensions;
		extensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
		if (this->owner_->portability_subset)
		{
			extensions.push_back("VK_KHR_portability_subset");
		}

		VkPhysicalDeviceVulkan12Features twelve = {};
		twelve.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
		twelve.timelineSemaphore = VK_TRUE;

		// ASKED FOR EXPLICITLY, THOUGH IT IS CORE. A 1.2 feature that is core
		// still has to be enabled at device creation to be used, which is the
		// commonest way a first Vulkan port finds vkWaitSemaphores refusing a
		// semaphore it just created.
		VkPhysicalDeviceFeatures2 features = {};
		features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
		features.pNext = &twelve;
		features.features.textureCompressionBC =
			this->owner_->block_compression ? VK_TRUE : VK_FALSE;

		VkDeviceCreateInfo description = {};
		description.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
		description.pNext = &features;
		description.queueCreateInfoCount = 1;
		description.pQueueCreateInfos = &queue;
		description.enabledExtensionCount =
			static_cast<uint32_t>(extensions.size());
		description.ppEnabledExtensionNames = extensions.data();

		VkDevice made = VK_NULL_HANDLE;
		check_vk(vkCreateDevice(this->owner_->physical_device, &description,
			nullptr, &made),
			"This Vulkan device would not be created");
		this->owner_->device = made;

		vkGetDeviceQueue(this->owner_->device, this->owner_->queue_family, 0,
			&this->owner_->queue);
	}

	void DeviceResources::create_frames()
	{
		VkDevice device = this->owner_->device;

		VkCommandPoolCreateInfo pool = {};
		pool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
		pool.queueFamilyIndex = this->owner_->queue_family;

		// NO RESET_COMMAND_BUFFER FLAG, AND THAT IS THE POINT OF A POOL PER
		// FRAME. The whole pool is reset at the top of the frame, which is one
		// call and lets the driver reuse the block; the per-buffer reset flag
		// asks it to track buffers individually instead, and buys nothing here
		// because nothing here ever resets one buffer on its own.
		for (int i = 0; i < frame_count; i++)
		{
			Frame& frame = this->frames_[static_cast<size_t>(i)];

			VkCommandPool command_pool = VK_NULL_HANDLE;
			check_vk(vkCreateCommandPool(device, &pool, nullptr,
				&command_pool),
				"A frame's command pool could not be created");
			frame.command_pool = command_pool;

			VkCommandBufferAllocateInfo allocation = {};
			allocation.sType =
				VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
			allocation.commandPool = frame.command_pool;
			allocation.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
			allocation.commandBufferCount = 1;

			VkCommandBuffer command_buffer = VK_NULL_HANDLE;
			check_vk(vkAllocateCommandBuffers(device, &allocation,
				&command_buffer),
				"A frame's command buffer could not be allocated");
			frame.commands = command_buffer;

			VkSemaphoreCreateInfo semaphore = {};
			semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
			VkSemaphore acquired = VK_NULL_HANDLE;
			check_vk(vkCreateSemaphore(device, &semaphore, nullptr,
				&acquired),
				"A frame's acquire semaphore could not be created");
			frame.acquired = acquired;

			frame.timeline_value = 0;
		}

		VkCommandPoolCreateInfo upload = {};
		upload.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
		upload.queueFamilyIndex = this->owner_->queue_family;
		upload.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
		VkCommandPool upload_pool = VK_NULL_HANDLE;
		check_vk(vkCreateCommandPool(device, &upload, nullptr,
			&upload_pool),
			"The upload command pool could not be created");
		this->upload_pool_ = upload_pool;
	}

	void DeviceResources::destroy_frames()
	{
		if (!this->owner_ || this->owner_->device == VK_NULL_HANDLE)
		{
			return;
		}

		VkDevice device = this->owner_->device;

		for (int i = 0; i < frame_count; i++)
		{
			Frame& frame = this->frames_[static_cast<size_t>(i)];

			for (VkDescriptorPool descriptor_pool : frame.descriptor_pools)
			{
				vkDestroyDescriptorPool(device, descriptor_pool, nullptr);
			}
			frame.descriptor_pools.clear();
			frame.descriptor_pool_in_use = 0;
			frame.descriptor_sets_taken = 0;

			destroy_vulkan_buffer(device, frame.vertices);
			destroy_vulkan_buffer(device, frame.transforms);

			if (frame.acquired != VK_NULL_HANDLE)
			{
				vkDestroySemaphore(device, frame.acquired, nullptr);
				frame.acquired = VK_NULL_HANDLE;
			}
			if (frame.command_pool != VK_NULL_HANDLE)
			{
				// Frees the command buffer with it, which is why the buffer is
				// not freed on its own.
				vkDestroyCommandPool(device, frame.command_pool, nullptr);
				frame.command_pool = VK_NULL_HANDLE;
				frame.commands = VK_NULL_HANDLE;
			}
			frame.timeline_value = 0;
		}

		this->recording_ = false;
		this->submitted_ = false;
	}

	VkRenderPass DeviceResources::create_render_pass(
		VkAttachmentLoadOp load) const
	{
		// ONE ATTACHMENT, ONE SUBPASS, AND loadOp IS LOAD RATHER THAN CLEAR.
		//
		// The obvious shape is a render pass that clears, which is what every
		// tutorial writes. It does not fit the seam:
		// begin_frame clears and submit() draws, and a client may call the
		// first without ever reaching the second - a frame begun and never
		// submitted (renderer.h) still cleared. A render pass that clears would
		// have to be begun in begin_frame and stay open across every call the
		// caller makes in between, including the ones that are allowed to
		// throw.
		//
		// So the clear is a vkCmdClearColorImage outside any render pass
		// (renderer.cpp, open_frame) and this pass loads what it finds. It
		// costs two image transitions around the clear, to TRANSFER_DST and
		// back to COLOR_ATTACHMENT, and buys a render pass whose whole life is
		// inside submit().
		//
		// `load` is LOAD for that pass. The post stage's pass on the colour
		// target is the same description with DONT_CARE, which keeps the two
		// compatible: one framebuffer and one set of pipelines serve both.
		VkAttachmentDescription colour = {};
		colour.format = this->colour_format_;
		colour.samples = VK_SAMPLE_COUNT_1_BIT;
		colour.loadOp = load;
		colour.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		colour.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		colour.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		colour.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
		colour.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

		VkAttachmentReference reference = {};
		reference.attachment = 0;
		reference.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

		VkSubpassDescription subpass = {};
		subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
		subpass.colorAttachmentCount = 1;
		subpass.pColorAttachments = &reference;

		// The clear that came before this pass, and the blit or the read-back
		// that comes after it. Both are also covered by the explicit barriers
		// transition_colour records; these are what make the pass correct on
		// its own terms rather than on its caller's.
		VkSubpassDependency dependencies[2] = {};
		dependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;
		dependencies[0].dstSubpass = 0;
		dependencies[0].srcStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT |
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		dependencies[0].srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT |
			VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
		dependencies[0].dstStageMask =
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		dependencies[0].dstAccessMask =
			VK_ACCESS_COLOR_ATTACHMENT_READ_BIT |
			VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

		dependencies[1].srcSubpass = 0;
		dependencies[1].dstSubpass = VK_SUBPASS_EXTERNAL;
		dependencies[1].srcStageMask =
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		dependencies[1].srcAccessMask =
			VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
		dependencies[1].dstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT;
		dependencies[1].dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;

		VkRenderPassCreateInfo description = {};
		description.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
		description.attachmentCount = 1;
		description.pAttachments = &colour;
		description.subpassCount = 1;
		description.pSubpasses = &subpass;
		description.dependencyCount = 2;
		description.pDependencies = dependencies;

		VkRenderPass made_render_pass = VK_NULL_HANDLE;
		check_vk(vkCreateRenderPass(this->owner_->device, &description, nullptr,
			&made_render_pass),
			load == VK_ATTACHMENT_LOAD_OP_LOAD
				? "The sprite render pass could not be created"
				: "The post render pass could not be created");
		return made_render_pass;
	}

	void DeviceResources::create_device_resources(bool startup)
	{
		if (this->window_ == nullptr)
		{
			throw std::invalid_argument(
				"Renderer::create_device requires a valid window handle.");
		}
#if defined(_WIN32) && !defined(LABRADOR_WINDOW_SDL3)
		if (IsWindow(static_cast<HWND>(this->window_)) == FALSE)
		{
			throw std::invalid_argument(
				"Renderer::create_device requires a valid Win32 window handle.");
		}
#endif
		if (this->owner_)
		{
			this->teardown_device();
		}
		this->owner_ = std::make_shared<VulkanDevice>();

		this->create_instance(startup);

		VkSurfaceKHR made_surface = VK_NULL_HANDLE;
#if defined(LABRADOR_WINDOW_SDL3)
		if (!SDL_Vulkan_CreateSurface(static_cast<SDL_Window*>(this->window_),
			this->owner_->instance, nullptr, &made_surface))
		{
			throw std::runtime_error(
				std::string("This window could not be given a Vulkan surface (") +
				SDL_GetError() + ").");
		}
#else
		VkWin32SurfaceCreateInfoKHR surface = {};
		surface.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
		surface.hinstance = GetModuleHandleW(nullptr);
		surface.hwnd = static_cast<HWND>(this->window_);
		check_vk(vkCreateWin32SurfaceKHR(this->owner_->instance, &surface,
			nullptr, &made_surface),
			"This window could not be given a Vulkan surface");
#endif
		this->surface_ = made_surface;

		this->select_physical_device(startup);
		this->create_logical_device();

		// The timeline, which is this backend's whole synchronisation model.
		VkSemaphoreTypeCreateInfo type = {};
		type.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
		type.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
		type.initialValue = 0;

		VkSemaphoreCreateInfo timeline = {};
		timeline.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
		timeline.pNext = &type;

		VkSemaphore made_timeline = VK_NULL_HANDLE;
		check_vk(vkCreateSemaphore(this->owner_->device, &timeline, nullptr,
			&made_timeline),
			"The frame timeline could not be created");
		this->timeline_ = made_timeline;
		this->timeline_value_ = 0;

		this->create_frames();
		this->render_pass_ = this->create_render_pass(
			VK_ATTACHMENT_LOAD_OP_LOAD);

		// THE POST PASS DISCARDS WHAT IT FINDS, because its first draw - the
		// post triangle - writes every pixel before an overlay view blends
		// over it in the same subpass (docs/effects.md#4.5).
		this->output_render_pass_ = this->create_render_pass(
			VK_ATTACHMENT_LOAD_OP_DONT_CARE);
	}

	void DeviceResources::create_colour_target()
	{
		const uint32_t width =
			static_cast<uint32_t>(std::max(this->output_size_.x, 1));
		const uint32_t height =
			static_cast<uint32_t>(std::max(this->output_size_.y, 1));

		this->colour_extent_ = { width, height };

		// EXACTLY THE SIZE THE SHELL SAID, WHICH A SWAPCHAIN IMAGE CANNOT BE.
		// renderer.h's back_buffer_size makes the size of the buffer a term of
		// the seam and says both Direct3D backends answer the size they were
		// told; this is how this backend answers the same, on an API whose
		// surface reports minImageExtent == maxImageExtent == the window.
		//
		// NOT SAMPLED: it is what present copies and read-back reads, and
		// nothing draws it as a texture.
		this->create_tracked_image(this->colour_,
			VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
			VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
			VK_IMAGE_USAGE_TRANSFER_DST_BIT,
			"The colour target");

		if (this->scene_wanted_)
		{
			this->create_scene_image();
		}
	}

	void DeviceResources::create_scene_image()
	{
		// THE COLOUR TARGET'S SIZE AND FORMAT, so the identity material writes
		// back the byte it read and every golden survives the redirect
		// (docs/effects.md#4). Sampled by the post pass, cleared by a
		// transfer, drawn into by the processed views.
		try
		{
			this->create_tracked_image(this->scene_,
				VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
				VK_IMAGE_USAGE_SAMPLED_BIT |
				VK_IMAGE_USAGE_TRANSFER_DST_BIT,
				"The post stage's scene target");
		}
		catch (...)
		{
			this->destroy_tracked_image(this->scene_);
			throw;
		}
	}

	void DeviceResources::create_tracked_image(TrackedImage& target,
		VkImageUsageFlags usage, const char* what)
	{
		// Against the loading pass. The post pass on the colour target differs
		// from it only in its load operation, so the two are compatible and
		// this one framebuffer serves both.
		const VulkanImageTarget created = create_vulkan_image_target(
			*this->owner_, this->render_pass_, this->colour_format_,
			this->colour_extent_, usage, what);
		target.image = created.image;
		target.memory = created.memory;
		target.view = created.view;
		target.framebuffer = created.framebuffer;

		// A fresh image is in no layout at all, which is what UNDEFINED means -
		// and the first barrier out of it is free, because the contents it
		// discards are contents nothing has written. BOTH MEMBERS, because there
		// is no submitted state to fall back to either: this image has never been
		// in a command buffer.
		target.layout = VK_IMAGE_LAYOUT_UNDEFINED;
		target.layout_submitted = VK_IMAGE_LAYOUT_UNDEFINED;
	}

	void DeviceResources::destroy_colour_target()
	{
		if (!this->owner_ || this->owner_->device == VK_NULL_HANDLE)
		{
			return;
		}

		this->destroy_tracked_image(this->scene_);
		this->destroy_tracked_image(this->colour_);
		this->colour_extent_ = { 0, 0 };
	}

	void DeviceResources::destroy_tracked_image(TrackedImage& target)
	{
		if (!this->owner_ || this->owner_->device == VK_NULL_HANDLE)
		{
			return;
		}

		VkDevice device = this->owner_->device;

		if (target.framebuffer != VK_NULL_HANDLE)
		{
			vkDestroyFramebuffer(device, target.framebuffer, nullptr);
			target.framebuffer = VK_NULL_HANDLE;
		}
		if (target.view != VK_NULL_HANDLE)
		{
			vkDestroyImageView(device, target.view, nullptr);
			target.view = VK_NULL_HANDLE;
		}
		if (target.image != VK_NULL_HANDLE)
		{
			vkDestroyImage(device, target.image, nullptr);
			target.image = VK_NULL_HANDLE;
		}
		if (target.memory != VK_NULL_HANDLE)
		{
			vkFreeMemory(device, target.memory, nullptr);
			target.memory = VK_NULL_HANDLE;
		}

		// The image is gone, so nothing is true of it in either sense.
		target.layout = VK_IMAGE_LAYOUT_UNDEFINED;
		target.layout_submitted = VK_IMAGE_LAYOUT_UNDEFINED;
	}

	void DeviceResources::set_scene_target(bool wanted)
	{
		this->scene_wanted_ = wanted;

		// Before a colour target, the flag is all there is: the colour
		// target's creation makes the scene with it.
		if (this->device() == VK_NULL_HANDLE ||
			this->colour_.image == VK_NULL_HANDLE ||
			wanted == this->has_scene_target())
		{
			return;
		}

		if (wanted)
		{
			this->create_scene_image();
			return;
		}

		// Called outside a frame, so every command that names the scene has
		// gone to the queue; what may still be reading it is a frame in
		// flight.
		this->wait_for_gpu();
		this->destroy_tracked_image(this->scene_);
	}

	bool DeviceResources::create_swapchain()
	{
		VkDevice device = this->owner_->device;

		VkSurfaceCapabilitiesKHR capabilities = {};
		check_vk(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
			this->owner_->physical_device, this->surface_, &capabilities),
			"This window's Vulkan surface could not be described");

		if ((capabilities.supportedUsageFlags &
			VK_IMAGE_USAGE_TRANSFER_DST_BIT) == 0u)
		{
			throw std::runtime_error("This window's Vulkan surface will not "
				"take a transfer, and this backend presents by blitting its "
				"own colour target into a swapchain image rather than drawing "
				"into one (device_resources.h says why).");
		}

		// WHAT THE SURFACE SAYS, NOT WHAT THE SHELL SAID. On Win32 the two
		// agree whenever the shell is keeping up, and where they do not the
		// surface is the only legal answer: minImageExtent and maxImageExtent
		// are both the window's client area, so a swapchain of any other size
		// is a validation error rather than a stretch. What the SEAM promises
		// is answered by the colour target above, which is why the two are
		// separate objects at all.
		VkExtent2D extent = capabilities.currentExtent;
		if (extent.width == extent_chosen_by_swapchain)
		{
			extent.width = std::clamp(this->colour_extent_.width,
				capabilities.minImageExtent.width,
				capabilities.maxImageExtent.width);
			extent.height = std::clamp(this->colour_extent_.height,
				capabilities.minImageExtent.height,
				capabilities.maxImageExtent.height);
		}

		if (extent.width == 0u || extent.height == 0u)
		{
			// A minimised window. There is nothing to present into and there
			// will be again; present() answers this by doing nothing rather
			// than by refusing, because drawing while minimised is not a
			// mistake: Application's loop stops drawing then, and an owner
			// with no minimised tick of its own does not
			// (WindowNotify::tick_minimized).
			//
			// AND THE OLD ONE IS RELEASED HERE, WHICH IS WHAT MAKES THAT
			// SENTENCE TRUE. Returning from this branch with swapchain_ still
			// naming the swapchain it declined to replace stops the two null
			// checks in present() that the paragraph above points at from ever
			// firing: destroy_swapchain is the only place that member is ever
			// cleared. The acquire is then answered VK_ERROR_OUT_OF_DATE_KHR by
			// a swapchain nothing is remaking, and end_frame throws out of the
			// message pump.
			//
			// SAFE TO DESTROY IT HERE because both callers have already waited
			// for the whole device - rebuild_swapchain does, and
			// create_window_size_dependent_resources does - which is the same
			// wait destroy_swapchain needs anywhere else.
			this->destroy_swapchain();
			this->swapchain_extent_ = extent;
			return true;
		}

		uint32_t formats = 0;
		check_vk(vkGetPhysicalDeviceSurfaceFormatsKHR(
			this->owner_->physical_device, this->surface_, &formats, nullptr),
			"This window's Vulkan surface formats could not be listed");
		std::vector<VkSurfaceFormatKHR> surface_formats(formats);
		check_vk(vkGetPhysicalDeviceSurfaceFormatsKHR(
			this->owner_->physical_device, this->surface_, &formats,
			surface_formats.data()),
			"This window's Vulkan surface formats could not be listed");

		// B8G8R8A8_UNORM if it is offered, which on Win32 it always is, and the
		// first thing offered otherwise.
		//
		// NOT THE _SRGB ONE, and the difference is the whole pixel contract. An
		// sRGB swapchain format makes the presentation engine convert what it
		// is handed, so the same bytes would come out lighter here than on the
		// four backends whose buffers are UNORM - and read_back_buffer would
		// still hand back the unconverted colour target, so nothing in
		// RenderPixelTests could see it. It would be visible only on screen,
		// only next to another backend.
		VkSurfaceFormatKHR chosen = surface_formats.empty()
			? VkSurfaceFormatKHR{ VK_FORMAT_B8G8R8A8_UNORM,
				VK_COLOR_SPACE_SRGB_NONLINEAR_KHR }
			: surface_formats[0];
		bool found_format = false;
		for (const VkSurfaceFormatKHR& candidate : surface_formats)
		{
			if (candidate.format == VK_FORMAT_B8G8R8A8_UNORM &&
				candidate.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
			{
				chosen = candidate;
				found_format = true;
				break;
			}
		}
		if (!found_format)
		{
			for (const VkSurfaceFormatKHR& candidate : surface_formats)
			{
				if (candidate.format == VK_FORMAT_R8G8B8A8_UNORM &&
					candidate.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
				{
					chosen = candidate;
					found_format = true;
					break;
				}
			}
		}
		if (!found_format)
		{
			for (const VkSurfaceFormatKHR& candidate : surface_formats)
			{
				if (candidate.format == VK_FORMAT_B8G8R8A8_UNORM ||
					candidate.format == VK_FORMAT_R8G8B8A8_UNORM)
				{
					chosen = candidate;
					break;
				}
			}
		}

		VkCompositeAlphaFlagBitsKHR composite_alpha =
			VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
		if ((capabilities.supportedCompositeAlpha &
			VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) == 0u)
		{
			const VkCompositeAlphaFlagBitsKHR fallbacks[] = {
				VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
				VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
				VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR,
			};
			for (const VkCompositeAlphaFlagBitsKHR flag : fallbacks)
			{
				if ((capabilities.supportedCompositeAlpha & flag) != 0u)
				{
					composite_alpha = flag;
					break;
				}
			}
		}

		uint32_t images = capabilities.minImageCount + 1;
		if (capabilities.maxImageCount > 0u &&
			images > capabilities.maxImageCount)
		{
			images = capabilities.maxImageCount;
		}

		VkSwapchainKHR previous = this->swapchain_;

		VkSwapchainCreateInfoKHR description = {};
		description.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
		description.surface = this->surface_;
		description.minImageCount = images;
		description.imageFormat = chosen.format;
		description.imageColorSpace = chosen.colorSpace;
		description.imageExtent = extent;
		description.imageArrayLayers = 1;
		description.imageUsage = swapchain_usage;
		description.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
		description.preTransform = capabilities.currentTransform;
		description.compositeAlpha = composite_alpha;

		// FIFO, WHICH IS THE ONLY MODE EVERY IMPLEMENTATION MUST HAVE, unless
		// set_vsync asked for none and the surface offers another -
		// choose_present_mode. FIFO is vsync-locked, the same answer both
		// Direct3D backends give by presenting with a sync interval of 1.
		const VkPresentModeKHR present_mode = this->choose_present_mode();
		description.presentMode = present_mode;
		description.clipped = VK_TRUE;
		description.oldSwapchain = previous;

		VkSwapchainKHR fresh = VK_NULL_HANDLE;
		const VkResult created = vkCreateSwapchainKHR(device, &description,
			nullptr, &fresh);

		// The old one is retired whether or not the new one was made: it was
		// handed to oldSwapchain, which puts it into a state where the only
		// legal thing left is to destroy it.
		this->destroy_swapchain();

		// AND A REMOVAL THAT SURFACES HERE IS ANSWERED RATHER THAN THROWN,
		// which is the second half of the recovery
		// create_window_size_dependent_resources' comment describes: a device
		// loss can land between the wait and this call, and this path runs
		// inside a window procedure, where a throw closes the window.
		// engine/render/d3d12/device_resources.cpp answers
		// DXGI_ERROR_DEVICE_REMOVED out of ResizeBuffers as well as out of the
		// wait, for the same reason.
		//
		// ONLY WHEN THERE WAS ONE TO REPLACE, for the reason the D3D12 file's
		// `if (this->swap_chain_)` gives without stating it: the recovery
		// re-enters this function with a fresh device and no previous
		// swapchain, so a device that is dead in a way a rebuild cannot fix
		// throws on the second attempt instead of recursing.
		if (created == VK_ERROR_DEVICE_LOST && previous != VK_NULL_HANDLE)
		{
			return false;
		}
		check_vk(created, "The swapchain could not be created");

		this->present_mode_ = present_mode;
		this->present_mode_stale_ = false;
		this->swapchain_ = fresh;
		this->swapchain_format_ = chosen.format;
		this->swapchain_extent_ = extent;

		uint32_t count = 0;
		check_vk(vkGetSwapchainImagesKHR(device, this->swapchain_, &count,
			nullptr), "The swapchain's images could not be listed");
		this->swapchain_images_.resize(count);
		check_vk(vkGetSwapchainImagesKHR(device, this->swapchain_, &count,
			this->swapchain_images_.data()),
			"The swapchain's images could not be listed");

		// ONE PER IMAGE, NOT ONE PER FRAME IN FLIGHT. A semaphore a present is
		// waiting on may not be reused until that present has finished with it,
		// and the presentation engine - not this file - decides which image
		// comes back when. Indexing by the acquired image is the only version
		// of this that is correct rather than usually correct.
		this->presentable_.resize(count, VK_NULL_HANDLE);
		VkSemaphoreCreateInfo semaphore = {};
		semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
		for (size_t i = 0; i < this->presentable_.size(); i++)
		{
			VkSemaphore presentable = VK_NULL_HANDLE;
			check_vk(vkCreateSemaphore(device, &semaphore, nullptr,
				&presentable),
				"A present semaphore could not be created");
			this->presentable_[i] = presentable;
		}

		return true;
	}

	VkPresentModeKHR DeviceResources::choose_present_mode() const
	{
		if (this->vsync_)
		{
			return VK_PRESENT_MODE_FIFO_KHR;
		}

		uint32_t count = 0;
		check_vk(vkGetPhysicalDeviceSurfacePresentModesKHR(
			this->owner_->physical_device, this->surface_, &count, nullptr),
			"This window's Vulkan present modes could not be listed");
		std::vector<VkPresentModeKHR> modes(count);
		check_vk(vkGetPhysicalDeviceSurfacePresentModesKHR(
			this->owner_->physical_device, this->surface_, &count,
			modes.data()),
			"This window's Vulkan present modes could not be listed");
		modes.resize(count);

		for (const VkPresentModeKHR wanted :
			{ VK_PRESENT_MODE_MAILBOX_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR })
		{
			if (std::find(modes.begin(), modes.end(), wanted) != modes.end())
			{
				return wanted;
			}
		}
		return VK_PRESENT_MODE_FIFO_KHR;
	}

	void DeviceResources::set_vsync(bool vsync) noexcept
	{
		if (vsync == this->vsync_)
		{
			return;
		}
		this->vsync_ = vsync;
		this->present_mode_stale_ = true;
	}

	const char* DeviceResources::present_mode_name() const noexcept
	{
		switch (this->present_mode_)
		{
		case VK_PRESENT_MODE_MAILBOX_KHR:
			return "mailbox";
		case VK_PRESENT_MODE_IMMEDIATE_KHR:
			return "immediate";
		default:
			return "fifo";
		}
	}

	bool DeviceResources::surface_has_area() const noexcept
	{
		if (!this->owner_ ||
			this->owner_->physical_device == VK_NULL_HANDLE ||
			this->surface_ == VK_NULL_HANDLE)
		{
			return false;
		}

		VkSurfaceCapabilitiesKHR capabilities = {};
		if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
			this->owner_->physical_device, this->surface_, &capabilities) !=
			VK_SUCCESS)
		{
			return false;
		}

		// The swapchain deciding is answered in create_swapchain with the
		// colour target's size - never zero, because that is clamped to at
		// least one in each direction. So a surface that says it is asking
		// has area by construction.
		if (capabilities.currentExtent.width == extent_chosen_by_swapchain)
		{
			return true;
		}

		return capabilities.currentExtent.width != 0u &&
			capabilities.currentExtent.height != 0u;
	}

	bool DeviceResources::rebuild_swapchain()
	{
		if (!this->owner_ || this->owner_->device == VK_NULL_HANDLE)
		{
			return true;
		}

		// A full device wait rather than the timeline one, and it has to be: a
		// present is queued work the timeline does not cover, so a swapchain
		// image the presentation engine is still reading is not something
		// wait_for_gpu can see.
		std::ignore = vkDeviceWaitIdle(this->owner_->device);

		if (!this->create_swapchain())
		{
			// AND THE ANSWER GOES BACK TO present(), for exactly the reason
			// execute()'s does: the rebuild destroys this frame's command
			// buffer along with everything else, so there is nothing left of
			// the frame the caller was in the middle of presenting.
			this->handle_device_lost();
			return false;
		}

		return true;
	}

	void DeviceResources::destroy_swapchain()
	{
		if (!this->owner_ || this->owner_->device == VK_NULL_HANDLE)
		{
			return;
		}

		VkDevice device = this->owner_->device;

		for (VkSemaphore semaphore : this->presentable_)
		{
			if (semaphore != VK_NULL_HANDLE)
			{
				vkDestroySemaphore(device, semaphore, nullptr);
			}
		}
		this->presentable_.clear();
		this->swapchain_images_.clear();

		if (this->swapchain_ != VK_NULL_HANDLE)
		{
			vkDestroySwapchainKHR(device, this->swapchain_, nullptr);
			this->swapchain_ = VK_NULL_HANDLE;
		}
	}

	void DeviceResources::create_window_size_dependent_resources()
	{
		// Nothing may be released while the GPU is still reading it, and the
		// colour target is the thing most likely to be.
		//
		// AND IT ANSWERS RATHER THAN THROWS, for the reason
		// engine/render/d3d12/device_resources.cpp gives at the same place: the
		// device-lost branch is a few lines below, this wait is the first thing
		// to touch the device after a removal, and a throw here unwinds out of
		// a window procedure, which the shell can only answer by closing the
		// window.
		if (!this->try_wait_for_gpu())
		{
			this->handle_device_lost();
			return;
		}

		if (this->owner_ && this->owner_->device != VK_NULL_HANDLE)
		{
			// Stronger than the timeline wait above, and it has to be: a
			// present is queued work the timeline does not cover, and a
			// swapchain image it is still reading cannot be destroyed.
			std::ignore = vkDeviceWaitIdle(this->owner_->device);
		}

		this->abandon_commands();
		this->destroy_colour_target();
		this->create_colour_target();

		// The second end of the recovery the paragraph above promises.
		// create_swapchain says why it answers.
		if (!this->create_swapchain())
		{
			this->handle_device_lost();
		}
	}

	bool DeviceResources::window_size_changed(int width, int height)
	{
		if (this->window_ == nullptr)
		{
			return false;
		}

		if (width == this->output_size_.x && height == this->output_size_.y)
		{
			return false;
		}

		this->output_size_ = Vector2I(width, height);

		this->create_window_size_dependent_resources();
		return true;
	}

	void DeviceResources::handle_device_lost()
	{
		// BEFORE ANYTHING IS DESTROYED, INCLUDING BY THE SHELL - not below the
		// notify that destroys most of it. Not every
		// route here is a device that has actually gone: an out-of-memory
		// answer from try_wait_for_gpu reaches this function with a live device
		// still executing a frame, and on_device_lost is what frees the
		// pipeline, both samplers, the layouts and the index buffer that frame
		// names. A wait that answers VK_ERROR_DEVICE_LOST costs nothing and is
		// ignored; a wait that was skipped is a free of something in flight.
		if (this->owner_ && this->owner_->device != VK_NULL_HANDLE)
		{
			std::ignore = vkDeviceWaitIdle(this->owner_->device);
		}

		if (this->notify_ != nullptr)
		{
			// AND IT IS WHAT KEEPS THE OLD DEVICE ALIVE JUST LONG ENOUGH. The
			// shell answers this by emptying the texture table
			// (render_resources.h, release_device_resources), and every texture
			// in it holds a shared_ptr to the VulkanDevice being replaced - so
			// the images are destroyed against the device that made them, in
			// the only window where that is still possible.
			this->notify_->on_device_lost();
		}

		this->destroy_device_objects();

		this->frame_index_ = 0;
		this->timeline_value_ = 0;

		this->create_device_resources();
		this->create_window_size_dependent_resources();

		if (this->notify_ != nullptr)
		{
			this->notify_->on_device_restored();
		}
	}

	// --- The frame's command buffer ------------------------------------------

	VkCommandBuffer DeviceResources::commands()
	{
		Frame& frame = this->frame();

		if (!this->recording_ && this->submitted_)
		{
			// A SECOND OPENING IN ONE FRAME, WHICH IS NOT A BEGIN. The buffer
			// has been to the queue already and is not in the state
			// vkBeginCommandBuffer takes; only a pool reset puts it back there,
			// and a pool may not be reset while anything from it is still
			// executing. The wait is on the value this frame's own submit
			// recorded, so it is exactly as long as it has to be - and it is
			// usually free, because the one caller that gets here is
			// read_back_buffer's, which has already waited for the whole queue.
			this->wait_for_frame();
			check_vk(vkResetCommandPool(this->owner_->device,
				frame.command_pool, 0),
				"The frame's command pool could not be reset");
			this->submitted_ = false;
		}

		if (!this->recording_)
		{
			VkCommandBufferBeginInfo begin = {};
			begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
			begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

			check_vk(vkBeginCommandBuffer(frame.commands, &begin),
				"The frame's command buffer could not be begun");
			this->recording_ = true;
		}

		return frame.commands;
	}

	bool DeviceResources::execute(VkSemaphore wait,
		VkPipelineStageFlags wait_stage, VkSemaphore signal)
	{
		if (!this->recording_)
		{
			return true;
		}

		Frame& frame = this->frame();

		const VkResult ended = vkEndCommandBuffer(frame.commands);
		if (ended != VK_SUCCESS)
		{
			this->abandon_commands();
			check_vk(ended, "The frame's command buffer could not be ended");
		}
		this->recording_ = false;

		// THE VALUE THIS SUBMIT WOULD SIGNAL, NOT YET THE COUNTER. The member
		// moves on below, only after the submit that makes it true.
		// Advancing first would mean that a submit failure which is not a
		// device loss - an out-of-memory answer, most plausibly - leaves
		// timeline_value_ naming a value nothing will ever signal, and
		// wait_for_gpu waits on it with UINT64_MAX. That is a hang where the
		// throw below is a message. engine/render/d3d12/device_resources.cpp
		// keeps the equivalent order: its waits target frame_fences_, written
		// only after a successful Signal.
		const uint64_t signalled = this->timeline_value_ + 1;

		// THE TIMELINE ALWAYS, THE BINARY ONE ONLY WHEN A PRESENT IS COMING.
		// Everything the CPU waits for is a value of the first; the second
		// exists because vkQueuePresentKHR takes binary semaphores and nothing
		// else.
		VkSemaphore signals[2] = { this->timeline_, signal };
		uint64_t signal_values[2] = { signalled, 0 };
		const uint64_t wait_value = 0;

		VkTimelineSemaphoreSubmitInfo timeline = {};
		timeline.sType = VK_STRUCTURE_TYPE_TIMELINE_SEMAPHORE_SUBMIT_INFO;
		timeline.waitSemaphoreValueCount =
			wait != VK_NULL_HANDLE ? 1u : 0u;
		timeline.pWaitSemaphoreValues = &wait_value;
		timeline.signalSemaphoreValueCount =
			signal != VK_NULL_HANDLE ? 2u : 1u;
		timeline.pSignalSemaphoreValues = signal_values;

		VkSubmitInfo submit = {};
		submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
		submit.pNext = &timeline;
		submit.waitSemaphoreCount = wait != VK_NULL_HANDLE ? 1u : 0u;
		submit.pWaitSemaphores = &wait;
		submit.pWaitDstStageMask = &wait_stage;
		submit.commandBufferCount = 1;
		submit.pCommandBuffers = &frame.commands;
		submit.signalSemaphoreCount = signal != VK_NULL_HANDLE ? 2u : 1u;
		submit.pSignalSemaphores = signals;

		const VkResult submitted = vkQueueSubmit(this->owner_->queue, 1,
			&submit, VK_NULL_HANDLE);

		if (submitted == VK_ERROR_DEVICE_LOST)
		{
			// The counter is not moved on: handle_device_lost puts it back to
			// zero along with everything else it rebuilds.
			this->handle_device_lost();
			return false;
		}
		if (submitted != VK_SUCCESS)
		{
			this->abandon_commands();
			check_vk(submitted, "The frame could not be submitted");
		}

		this->timeline_value_ = signalled;
		this->submitted_ = true;

		// EVERYTHING RECORDED HAS NOW BEEN SUBMITTED, which is the whole of
		// what makes the tracked layout true rather than pending. Written here
		// and nowhere else: a transition is recorded by transition_colour and
		// by a render pass's finalLayout, and neither of those has happened
		// until this line runs. EVERY TRACKED IMAGE: the scene's transitions
		// ride in the same buffer as the colour target's.
		this->colour_.layout_submitted = this->colour_.layout;
		this->scene_.layout_submitted = this->scene_.layout;

		// WHICH FRAME'S WORK THIS WAS, RECORDED FOR THE PASS THAT REUSES IT.
		// Written after every submit rather than only at a present, for the
		// reason engine/render/d3d12/device_resources.h gives on signal_frame:
		// a client that draws, submits and never presents is not hypothetical,
		// and under signal-at-present it would reset a command pool the GPU was
		// still reading.
		frame.timeline_value = this->timeline_value_;
		return true;
	}

	void DeviceResources::abandon_commands()
	{
		if (!this->owner_ || this->owner_->device == VK_NULL_HANDLE)
		{
			return;
		}

		Frame& frame = this->frame();
		if (frame.command_pool == VK_NULL_HANDLE)
		{
			return;
		}

		// RESET, NOT EXECUTED, AND WHOEVER CALLS THIS HAS ALREADY WAITED. A
		// command pool may not be reset while anything allocated from it is
		// still executing: begin_frame has run wait_for_frame, and the resize
		// path a full device wait. There is no third caller.
		//
		// CHECKED, because the flags below say the buffer is back in its
		// initial state, and a reset that ran out of memory has not put it
		// there: vkBeginCommandBuffer on it would be invalid usage rather than
		// a named failure. vkResetDescriptorPool below is defined always to
		// succeed, which is why it alone is ignored.
		check_vk(vkResetCommandPool(this->owner_->device,
			frame.command_pool, 0),
			"The frame's command pool could not be reset");
		this->recording_ = false;
		this->submitted_ = false;

		// The descriptor sets this frame allocated go with what recorded them.
		// Resetting a pool frees every set in it at once, which is the whole
		// reason they are allocated per run and never tracked individually.
		for (VkDescriptorPool pool : frame.descriptor_pools)
		{
			std::ignore = vkResetDescriptorPool(this->owner_->device, pool, 0);
		}
		frame.descriptor_pool_in_use = 0;
		frame.descriptor_sets_taken = 0;

		// AND THE LAYOUT TRACKING GOES BACK TO WHAT THE LAST SUBMIT LEFT, WHICH
		// IS NOT TIDINESS. The barriers that moved the colour target into a
		// layout were IN the commands this just discarded, so the member saying
		// where it is has stopped being true - it describes a transition that
		// will never execute. What IS true is what the executed commands left,
		// which is the second member, and assigning it is right in both
		// directions at once: it forgets a discarded transition and it keeps
		// one that has already run.
		//
		// ONLY THE VALIDATION LAYERS SEE THIS GO WRONG. On
		// tests/render/pixel_tests.cpp's "a frame that is never submitted
		// contributes nothing" - a frame whose clear is recorded and dropped,
		// followed by one that begins a render pass expecting the layout the
		// dropped clear would have left - every assertion passes either way,
		// because the render pass loads an attachment the clear had just
		// filled.
		//
		// WHY NOT RESET THE LAYOUT UNCONDITIONALLY. Its one per-frame caller is
		// Renderer::begin_frame, where nothing has been thrown away: present()
		// left the image a TRANSFER_SRC and execute() submitted the barrier
		// that put it there. Forgetting that would make transition_colour build
		// the frame's opening barrier with stage_of(UNDEFINED) as its source,
		// which is TOP_OF_PIPE and orders nothing - leaving frame N+1's clear
		// unordered against frame N's present-time read of the same image.
		// Synchronization validation reports that as
		// SYNC-HAZARD-WRITE-AFTER-READ against vkCmdCopyImage; the default
		// layer configuration does not check for it. docs/review/vulkan/
		// carries the settings file that turns it on.
		//
		// WHY NOT A FLAG FOR "A COMMAND BUFFER IS OPEN". That asks a different
		// question from whether the transitions in it ran: a frame that submits
		// and then records again - read_back_buffer reopens the buffer through
		// commands() - and is then abandoned would have a live, executed layout
		// thrown away. Tracking the submitted layout answers both cases with
		// one assignment and no branch, and when nothing has been recorded
		// since the last submit the two are equal and this line does nothing.
		//
		// THE RESIZE CALLER NEEDS NOTHING FROM THIS LINE, which is worth
		// knowing before anybody narrows it: destroy_colour_target and
		// create_colour_target both set the members themselves, immediately
		// after this returns.
		//
		// THE D3D12 BACKEND CANNOT HAVE THIS, AND THE DIFFERENCE IS ONE LINE OF
		// ITS open_frame: it executes the clear immediately, so its
		// back_buffer_state is true the moment it is written. This backend
		// records the whole frame into one command buffer and submits once,
		// which is cheaper and puts the burden here.
		//
		// AND THE SCENE TARGET THE SAME, for the same reason: a frame's clear
		// and its views' pass move it too, and missing it here is the hazard
		// above for the post stage's input.
		this->colour_.layout = this->colour_.layout_submitted;
		this->scene_.layout = this->scene_.layout_submitted;
	}

	// --- Presentation ---------------------------------------------------------

	void DeviceResources::present()
	{
		if (this->swapchain_ == VK_NULL_HANDLE)
		{
			// Minimised, or a swapchain that could not be made at this size.
			// Whatever the frame recorded still goes to the GPU, so a client
			// that draws while minimised is doing ordinary work rather than
			// accumulating it - and its answer is honoured here as everywhere
			// else, because a device lost inside it has already put the frame
			// index back to zero.
			if (!this->execute())
			{
				return;
			}

			// AND THIS IS WHERE THE WINDOW COMING BACK IS NOTICED, because
			// nothing else in the tree will notice it.
			// engine/app/win32/window.cpp turns a restore into on_resuming and
			// forwards no size, so window_size_changed is never called and
			// create_window_size_dependent_resources never runs - which would
			// make the state create_swapchain calls temporary permanent
			// instead, and a window that stops drawing when it is restored is
			// worse than one that dies when it is minimised.
			//
			// ASKED OF THE SURFACE RATHER THAN OF THE SHELL, for the same
			// reason create_swapchain takes its extent from there: the surface
			// is the only thing that knows, and the presentation engine
			// saying so with no window message anywhere near it is the term
			// this backend exists to stress (device_resources.h). It costs one
			// capabilities probe per frame in a state where nothing is being
			// drawn to a screen at all.
			if (this->surface_has_area() && !this->rebuild_swapchain())
			{
				return;
			}

			this->frame_index_ = (this->frame_index_ + 1) % frame_count;
			return;
		}

		// A SWAPCHAIN MADE FOR THE OTHER VSYNC IS ANSWERED AS AN OUT-OF-DATE
		// ONE, by the branch below and without asking it for an image first:
		// the present mode is fixed at creation, and the frame being presented
		// is in the colour target, which a swapchain rebuild keeps.
		uint32_t image = 0;
		VkResult acquired = this->present_mode_stale_
			? VK_ERROR_OUT_OF_DATE_KHR
			: vkAcquireNextImageKHR(this->owner_->device,
				this->swapchain_, UINT64_MAX, this->frame().acquired,
				VK_NULL_HANDLE, &image);

		if (acquired == VK_ERROR_OUT_OF_DATE_KHR)
		{
			// THE NEWS THE SEAM HAS NO DOOR FOR, AND IT NEEDS NONE. A
			// presentation engine can declare its images stale with no window
			// message anywhere near it - docs/port/android.md calls this the
			// term the fifth backend exists to stress - and what it invalidates
			// is the swapchain, which is not what the seam calls the back
			// buffer. So it is answered here, in full, and
			// Renderer::window_size_changed never hears about it.
			if (!this->rebuild_swapchain())
			{
				return;
			}

			// A window that went away between the acquire and the rebuild -
			// minimised, most often. Reachable because create_swapchain
			// releases the swapchain it declines to replace.
			if (this->swapchain_ == VK_NULL_HANDLE)
			{
				if (this->execute())
				{
					this->frame_index_ =
						(this->frame_index_ + 1) % frame_count;
				}
				return;
			}

			acquired = vkAcquireNextImageKHR(this->owner_->device,
				this->swapchain_, UINT64_MAX, this->frame().acquired,
				VK_NULL_HANDLE, &image);
		}

		if (acquired == VK_ERROR_DEVICE_LOST)
		{
			this->handle_device_lost();
			return;
		}
		if (acquired != VK_SUCCESS && acquired != VK_SUBOPTIMAL_KHR)
		{
			check_vk(acquired, "No swapchain image could be acquired");
		}

		Frame& current = this->frame();
		VkCommandBuffer commands = this->commands();

		this->transition_colour(VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);

		VkImage target = this->swapchain_images_[static_cast<size_t>(image)];

		// THE SOURCE STAGE IS THE STAGE THE ACQUIRE SEMAPHORE IS WAITED AT, AND
		// THE TWO HAVE TO BE THE SAME ONE - see the execute() below, which
		// passes VK_PIPELINE_STAGE_TRANSFER_BIT as the wait stage. This is
		// the image the presentation engine touched last. A semaphore wait's
		// second scope is the batch's commands at the waited stages AND LATER;
		// a TOP_OF_PIPE source is earlier than all of them, so the transition
		// - which out of UNDEFINED may discard the contents and re-initialise
		// the compression metadata - would not be ordered after the
		// presentation engine finished with the image at all. Synchronization
		// validation reports that as SYNC-HAZARD-WRITE-AFTER-READ against
		// vkAcquireNextImageKHR. TOP_OF_PIPE is right only for an image
		// nothing has touched, such as the upload barrier in
		// texture_factory.cpp.
		VkImageMemoryBarrier to_destination = image_barrier(target,
			VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
		vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT,
			VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1,
			&to_destination);

		VkImageSubresourceLayers layers = {};
		layers.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		layers.layerCount = 1;

		// A COPY WHEN THE TWO AGREE AND A BLIT WHEN THEY DO NOT, which is the
		// same distinction DXGI_SCALING_STRETCH makes for the Direct3D
		// backends and makes invisibly. They agree whenever the shell is
		// keeping up; the state where they do not is a drag-resize, which
		// renderer.h's back_buffer_size describes and which this backend can be
		// in for the same reason those two can.
		//
		// AND "AGREE" IS THE FORMAT AS WELL AS THE EXTENT, which is not a
		// theoretical term on the platform this backend exists for.
		// create_swapchain asks for B8G8R8A8_UNORM and takes the first thing
		// offered when it is not there - always there on Win32, not promised
		// anywhere else - and vkCmdCopyImage does not convert: it reinterprets.
		// A surface offering RGBA and not BGRA would present every frame with
		// red and blue swapped while read_back_buffer, which reads the colour
		// target rather than the swapchain, stayed clean and every golden image
		// with it. vkCmdBlitImage converts, so the branch that already exists
		// for a size mismatch is the whole answer.
		if (this->colour_extent_.width == this->swapchain_extent_.width &&
			this->colour_extent_.height == this->swapchain_extent_.height &&
			this->swapchain_format_ == this->colour_format_)
		{
			VkImageCopy copy = {};
			copy.srcSubresource = layers;
			copy.dstSubresource = layers;
			copy.extent = { this->colour_extent_.width,
				this->colour_extent_.height, 1 };

			vkCmdCopyImage(commands, this->colour_.image,
				VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, target,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
		}
		else
		{
			VkImageBlit blit = {};
			blit.srcSubresource = layers;
			blit.srcOffsets[1] = {
				static_cast<int32_t>(this->colour_extent_.width),
				static_cast<int32_t>(this->colour_extent_.height), 1 };
			blit.dstSubresource = layers;
			blit.dstOffsets[1] = {
				static_cast<int32_t>(this->swapchain_extent_.width),
				static_cast<int32_t>(this->swapchain_extent_.height), 1 };

			vkCmdBlitImage(commands, this->colour_.image,
				VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, target,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit,
				VK_FILTER_LINEAR);
		}

		VkImageMemoryBarrier to_present = image_barrier(target,
			VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
			VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
		to_present.dstAccessMask = 0;
		vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT,
			VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, 1,
			&to_present);

		// THE WAIT STAGE IS THE ONE THE to_destination BARRIER ABOVE NAMES AS
		// ITS SOURCE, and the argument for why is up there. Changing this one
		// without changing that one puts the transition back outside the
		// acquire's ordering.
		if (!this->execute(current.acquired, VK_PIPELINE_STAGE_TRANSFER_BIT,
			this->presentable_[static_cast<size_t>(image)]))
		{
			// The device went away inside that submit and everything has been
			// rebuilt, which includes the swapchain the image index below names
			// and the semaphore the present would wait on. There is nothing
			// left of this frame to present.
			return;
		}

		VkPresentInfoKHR presentation = {};
		presentation.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
		presentation.waitSemaphoreCount = 1;
		presentation.pWaitSemaphores =
			&this->presentable_[static_cast<size_t>(image)];
		presentation.swapchainCount = 1;
		presentation.pSwapchains = &this->swapchain_;
		presentation.pImageIndices = &image;

		const VkResult presented = vkQueuePresentKHR(this->owner_->queue,
			&presentation);

		if (presented == VK_ERROR_DEVICE_LOST)
		{
			this->handle_device_lost();
			return;
		}
		if (presented == VK_ERROR_OUT_OF_DATE_KHR ||
			presented == VK_SUBOPTIMAL_KHR)
		{
			// Rebuilt for the next frame rather than for this one, which has
			// already been presented into an image the engine says is stale.
			// One frame at the old size is what a resize costs everywhere else
			// in this tree too.
			if (!this->rebuild_swapchain())
			{
				// handle_device_lost has put the frame index back to zero, so
				// this must not move it on.
				return;
			}
		}
		else
		{
			check_vk(presented, "The frame could not be presented");
		}

		this->frame_index_ = (this->frame_index_ + 1) % frame_count;
	}

	// --- The timeline ---------------------------------------------------------

	void DeviceResources::wait_for_frame()
	{
		const uint64_t target = this->frame().timeline_value;
		if (target == 0 || this->timeline_ == VK_NULL_HANDLE)
		{
			return;
		}

		check_vk(this->wait_for_value(target),
			"The wait for this frame's previous pass did not finish");
	}

	void DeviceResources::wait_for_gpu()
	{
		if (this->timeline_ == VK_NULL_HANDLE || this->timeline_value_ == 0)
		{
			return;
		}

		check_vk(this->wait_for_value(this->timeline_value_),
			"The wait for the GPU did not finish");
	}

	bool DeviceResources::try_wait_for_gpu() noexcept
	{
		if (!this->owner_ || this->owner_->device == VK_NULL_HANDLE ||
			this->timeline_ == VK_NULL_HANDLE || this->timeline_value_ == 0)
		{
			return true;
		}

		return this->wait_for_value(this->timeline_value_) == VK_SUCCESS;
	}

	VkResult DeviceResources::wait_for_value(uint64_t value) noexcept
	{
		VkSemaphoreWaitInfo wait = {};
		wait.sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO;
		wait.semaphoreCount = 1;
		wait.pSemaphores = &this->timeline_;
		wait.pValues = &value;

		return vkWaitSemaphores(this->owner_->device, &wait, UINT64_MAX);
	}

	// --- The colour target ----------------------------------------------------

	void DeviceResources::transition_colour(VkImageLayout layout)
	{
		this->transition(this->colour_, layout);
	}

	void DeviceResources::transition_scene(VkImageLayout layout)
	{
		this->transition(this->scene_, layout);
	}

	void DeviceResources::transition(TrackedImage& target,
		VkImageLayout layout)
	{
		if (target.layout == layout)
		{
			return;
		}

		const VkImageMemoryBarrier barrier = image_barrier(target.image,
			target.layout, layout);

		vkCmdPipelineBarrier(this->commands(), stage_of(target.layout),
			stage_of(layout), 0, 0, nullptr, 0, nullptr, 1, &barrier);

		target.layout = layout;
	}

	// --- The frame's buffers --------------------------------------------------

	void DeviceResources::reserve_vertices(VkDeviceSize bytes)
	{
		Frame& frame = this->frame();
		if (bytes == 0 || frame.vertices.bytes >= bytes)
		{
			return;
		}

		// GROWN, NOT WRAPPED, and doubled so that a frame that grows once does
		// not grow again on the next sprite. The D3D12 backend reaches the same
		// answer with pages and the GL one by letting its vertex store grow
		// without a cap; what none of the three does is overwrite memory a
		// draw call already recorded points at.
		//
		// SAFE TO DESTROY THE OLD ONE HERE, which is the only reason this can
		// be a resize rather than a pool: the caller is submit(), which is
		// single-threaded and past wait_for_frame, so nothing the GPU is
		// reading lives in this frame's buffer.
		VkDeviceSize wanted = frame.vertices.bytes > 0
			? frame.vertices.bytes : 64u * 1024u;
		while (wanted < bytes)
		{
			wanted *= 2u;
		}

		destroy_vulkan_buffer(this->owner_->device, frame.vertices);
		frame.vertices = create_vulkan_buffer(*this->owner_, wanted,
			VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
			VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
			"The frame's vertex buffer");
	}

	void DeviceResources::reserve_transforms(VkDeviceSize bytes)
	{
		Frame& frame = this->frame();
		if (bytes == 0 || frame.transforms.bytes >= bytes)
		{
			return;
		}

		VkDeviceSize wanted = frame.transforms.bytes > 0
			? frame.transforms.bytes : 4u * 1024u;
		while (wanted < bytes)
		{
			wanted *= 2u;
		}

		destroy_vulkan_buffer(this->owner_->device, frame.transforms);
		frame.transforms = create_vulkan_buffer(*this->owner_, wanted,
			VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
			VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
			"The frame's transform buffer");
	}

	VkDescriptorSet DeviceResources::allocate_descriptor_set(
		VkDescriptorSetLayout layout)
	{
		Frame& frame = this->frame();

		// A FULL POOL IS COUNTED, NOT DISCOVERED. Every set this asks for takes
		// one uniform buffer, one image and at most samplers_per_set samplers -
		// a sprite run one, the post pass two - so how many a pool holds is a
		// number this file chose, and the pool is done when that many have
		// come out of it. Asking and reacting to
		// VK_ERROR_OUT_OF_POOL_MEMORY is the other way to write this and is
		// worse in the direction that matters: a driver refusing for any other
		// reason turns the retry into a spin.
		if (frame.descriptor_sets_taken >= sets_per_pool &&
			!frame.descriptor_pools.empty())
		{
			frame.descriptor_pool_in_use++;
			frame.descriptor_sets_taken = 0;
		}

		// TAKEN ONCE AND KEPT FOR THE LIFE OF THE PROCESS, because the frame
		// that needed a sixth pool will need one again. Resetting a pool is
		// what makes its sets free; destroying it would be paying for the
		// discovery every frame.
		if (frame.descriptor_pool_in_use >= frame.descriptor_pools.size())
		{
			const VkDescriptorPoolSize sizes[] =
			{
				{ VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, sets_per_pool },
				{ VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, sets_per_pool },
				{ VK_DESCRIPTOR_TYPE_SAMPLER, sets_per_pool * samplers_per_set },
			};

			VkDescriptorPoolCreateInfo description = {};
			description.sType =
				VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
			description.maxSets = sets_per_pool;
			description.poolSizeCount = 3;
			description.pPoolSizes = sizes;

			VkDescriptorPool fresh = VK_NULL_HANDLE;
			check_vk(vkCreateDescriptorPool(this->owner_->device,
				&description, nullptr, &fresh),
				"A frame's descriptor pool could not be created");
			frame.descriptor_pools.push_back(fresh);
			frame.descriptor_sets_taken = 0;
		}

		VkDescriptorSetAllocateInfo allocation = {};
		allocation.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
		allocation.descriptorPool =
			frame.descriptor_pools[frame.descriptor_pool_in_use];
		allocation.descriptorSetCount = 1;
		allocation.pSetLayouts = &layout;

		VkDescriptorSet set = VK_NULL_HANDLE;
		check_vk(vkAllocateDescriptorSets(this->owner_->device, &allocation,
			&set), "A run's descriptor set could not be allocated");

		frame.descriptor_sets_taken++;
		return set;
	}

	// --- Uploads --------------------------------------------------------------

	VkCommandBuffer DeviceResources::begin_upload()
	{
		VkCommandBufferAllocateInfo allocation = {};
		allocation.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
		allocation.commandPool = this->upload_pool_;
		allocation.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
		allocation.commandBufferCount = 1;

		VkCommandBuffer commands = VK_NULL_HANDLE;
		check_vk(vkAllocateCommandBuffers(this->owner_->device, &allocation,
			&commands), "An upload command buffer could not be allocated");

		VkCommandBufferBeginInfo begin = {};
		begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
		begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
		try
		{
			check_vk(vkBeginCommandBuffer(commands, &begin),
				"An upload command buffer could not be begun");
		}
		catch (...)
		{
			vkFreeCommandBuffers(this->owner_->device, this->upload_pool_, 1,
				&commands);
			throw;
		}

		return commands;
	}

	void DeviceResources::end_upload(VkCommandBuffer commands)
	{
		// Ending the recording can fail before the submit's cleanup is reached.
		// Nothing has sent this buffer to the queue, so release it on that
		// path too and preserve the original Vulkan error.
		try
		{
			check_vk(vkEndCommandBuffer(commands),
				"An upload command buffer could not be ended");
		}
		catch (...)
		{
			vkFreeCommandBuffers(this->owner_->device, this->upload_pool_, 1,
				&commands);
			throw;
		}

		// THE SAME RULE execute() STATES: the counter moves on after the submit
		// that makes it true, not before. This one has no device-lost branch to
		// answer with and deliberately keeps none - end_upload is reached from
		// inside handle_device_lost's own restore, where the index buffer is
		// re-uploaded, so calling it back from here would recurse. A load path
		// that throws is what the seam permits (engine/render/
		// resource_factory.h); a load path that leaves every later wait
		// blocking for ever on a value nothing will signal is not.
		const uint64_t signalled = this->timeline_value_ + 1;

		VkTimelineSemaphoreSubmitInfo timeline = {};
		timeline.sType = VK_STRUCTURE_TYPE_TIMELINE_SEMAPHORE_SUBMIT_INFO;
		timeline.signalSemaphoreValueCount = 1;
		timeline.pSignalSemaphoreValues = &signalled;

		VkSubmitInfo submit = {};
		submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
		submit.pNext = &timeline;
		submit.commandBufferCount = 1;
		submit.pCommandBuffers = &commands;
		submit.signalSemaphoreCount = 1;
		submit.pSignalSemaphores = &this->timeline_;

		const VkResult submitted = vkQueueSubmit(this->owner_->queue, 1,
			&submit, VK_NULL_HANDLE);
		if (submitted != VK_SUCCESS)
		{
			vkFreeCommandBuffers(this->owner_->device, this->upload_pool_, 1,
				&commands);
			check_vk(submitted, "An upload could not be submitted");
		}

		this->timeline_value_ = signalled;

		// A FULL STALL PER UPLOAD, AND IT IS THE RIGHT ANSWER HERE RATHER THAN
		// A SHORTCUT - the same sentence engine/render/d3d12/texture_factory.cpp
		// writes about its own. The staging buffer above this call is a local
		// and the GPU has to be done reading it before it goes; the
		// alternative is a pool and a lifetime rule for a path that reads files
		// off a disk.
		//
		// AND THE COMMAND BUFFER GOES BACK EVEN IF THE WAIT THROWS, which it
		// can: a throwing call sits between a handle being taken and being
		// released, and a device that answered a wait with an error is one
		// whose next upload should not also have leaked a buffer from the pool.
		// Raw Vulkan handles and VulkanBuffer have no destructor, so every
		// throwing path in this folder puts its handles back by hand.
		try
		{
			this->wait_for_gpu();
		}
		catch (...)
		{
			const VkResult waited = vkDeviceWaitIdle(this->owner_->device);
			if (waited == VK_SUCCESS || waited == VK_ERROR_DEVICE_LOST)
			{
				vkFreeCommandBuffers(this->owner_->device, this->upload_pool_, 1,
					&commands);
			}
			throw;
		}

		vkFreeCommandBuffers(this->owner_->device, this->upload_pool_, 1,
			&commands);
	}
}
