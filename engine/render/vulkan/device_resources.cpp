#include "engine/render/vulkan/device_resources.h"

#include "engine/render/vulkan/device_setup.h"

#if defined(LABRADOR_WINDOW_SDL3)
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_vulkan.h>
#endif

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace labrador
{
	namespace
	{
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
		// old device alive until it does.
		this->owner_.reset();
	}

	void DeviceResources::teardown_device()
	{
		if (this->owner_ && this->owner_->device != VK_NULL_HANDLE)
		{
			std::ignore = this->try_wait_for_gpu();
			std::ignore = vkDeviceWaitIdle(this->owner_->device);
		}
		this->destroy_device_objects();
		this->frame_index_ = 0;
		this->timeline_value_ = 0;
		this->recording_ = false;
		this->marker_depth_ = 0;
		this->submitted_ = false;
	}

	void DeviceResources::set_window(void* window, int width, int height)
	{
		this->window_ = window;
		this->output_size_ = Vector2I(width, height);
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
		this->marker_depth_ = 0;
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

		create_vulkan_instance(*this->owner_, startup);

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

		select_vulkan_physical_device(*this->owner_, this->surface_, startup);
		create_vulkan_logical_device(*this->owner_);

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
		const VkExtent2D extent = {
			static_cast<uint32_t>(std::max(this->output_size_.x, 1)),
			static_cast<uint32_t>(std::max(this->output_size_.y, 1))
		};

		// EXACTLY THE SIZE THE SHELL SAID, WHICH A SWAPCHAIN IMAGE CANNOT BE.
		// renderer.h's back_buffer_size makes the size of the buffer a term of
		// the seam and says Direct3D 11 answers the size it was told; this is
		// how this backend answers the same, on an API whose surface reports
		// minImageExtent == maxImageExtent == the window.
		//
		// NOT SAMPLED: it is what present copies and read-back reads, and
		// nothing draws it as a texture.
		this->create_tracked_image(this->colour_, extent,
			VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
			VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
			VK_IMAGE_USAGE_TRANSFER_DST_BIT,
			"The colour target");

		if (this->scene_wanted_)
		{
			try
			{
				this->create_tracked_image(this->scene_, extent,
					VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
					VK_IMAGE_USAGE_SAMPLED_BIT |
					VK_IMAGE_USAGE_TRANSFER_DST_BIT,
					"The post stage's scene target");
			}
			catch (...)
			{
				this->destroy_tracked_image(this->colour_);
				throw;
			}
		}

		this->colour_extent_ = extent;
	}

	void DeviceResources::create_scene_image()
	{
		// THE COLOUR TARGET'S SIZE AND FORMAT, so the identity material writes
		// back the byte it read and every golden survives the redirect
		// (docs/effects.md#4). Sampled by the post pass, cleared by a
		// transfer, drawn into by the processed views.
		this->create_tracked_image(this->scene_, this->colour_extent_,
			VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
			VK_IMAGE_USAGE_SAMPLED_BIT |
			VK_IMAGE_USAGE_TRANSFER_DST_BIT,
			"The post stage's scene target");
	}

	void DeviceResources::create_tracked_image(TrackedImage& target,
		const VkExtent2D& extent, VkImageUsageFlags usage, const char* what)
	{
		// Against the loading pass. The post pass on the colour target differs
		// from it only in its load operation, so the two are compatible and
		// this one framebuffer serves both.
		target.target = create_vulkan_image_target(
			*this->owner_, this->render_pass_, this->colour_format_,
			extent, usage, what);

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

		destroy_vulkan_image_target(this->owner_->device, target.target);

		// The image is gone, so nothing is true of it in either sense.
		target.layout = VK_IMAGE_LAYOUT_UNDEFINED;
		target.layout_submitted = VK_IMAGE_LAYOUT_UNDEFINED;
	}

	void DeviceResources::set_scene_target(bool wanted)
	{
		// Before a colour target, the flag is all there is: the colour
		// target's creation makes the scene with it.
		if (this->device() == VK_NULL_HANDLE ||
			this->colour_.target.image == VK_NULL_HANDLE ||
			wanted == this->has_scene_target())
		{
			this->scene_wanted_ = wanted;
			return;
		}

		if (wanted)
		{
			this->create_scene_image();
			this->scene_wanted_ = true;
			return;
		}

		// Called outside a frame, so every command that names the scene has
		// gone to the queue; what may still be reading it is a frame in
		// flight.
		this->wait_for_gpu();
		this->destroy_tracked_image(this->scene_);
		this->scene_wanted_ = false;
	}

	bool DeviceResources::choose_swapchain_format(VkSurfaceFormatKHR& out,
		bool allow_recovery) const
	{
		uint32_t formats = 0;
		const VkResult count_result = vkGetPhysicalDeviceSurfaceFormatsKHR(
			this->owner_->physical_device, this->surface_, &formats, nullptr);
		if ((count_result == VK_ERROR_DEVICE_LOST ||
				count_result == VK_ERROR_SURFACE_LOST_KHR) &&
			allow_recovery)
		{
			return false;
		}
		check_vk(count_result,
			"This window's Vulkan surface formats could not be listed");
		std::vector<VkSurfaceFormatKHR> surface_formats(formats);
		if (formats > 0u)
		{
			const VkResult list_result = vkGetPhysicalDeviceSurfaceFormatsKHR(
				this->owner_->physical_device, this->surface_, &formats,
				surface_formats.data());
			if ((list_result == VK_ERROR_DEVICE_LOST ||
					list_result == VK_ERROR_SURFACE_LOST_KHR) &&
				allow_recovery)
			{
				return false;
			}
			check_vk(list_result,
				"This window's Vulkan surface formats could not be listed");
			surface_formats.resize(formats);
		}

		if (surface_formats.empty() ||
			(surface_formats.size() == 1u &&
				surface_formats[0].format == VK_FORMAT_UNDEFINED))
		{
			out = VkSurfaceFormatKHR{ VK_FORMAT_B8G8R8A8_UNORM,
				VK_COLOR_SPACE_SRGB_NONLINEAR_KHR };
			return true;
		}

		// B8G8R8A8_UNORM if it is offered, which on Win32 it always is, and the
		// first thing offered otherwise.
		VkSurfaceFormatKHR chosen = surface_formats[0];
		for (const VkSurfaceFormatKHR& candidate : surface_formats)
		{
			if (candidate.format == VK_FORMAT_B8G8R8A8_UNORM &&
				candidate.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
			{
				out = candidate;
				return true;
			}
		}
		for (const VkSurfaceFormatKHR& candidate : surface_formats)
		{
			if (candidate.format == VK_FORMAT_R8G8B8A8_UNORM &&
				candidate.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
			{
				out = candidate;
				return true;
			}
		}
		for (const VkSurfaceFormatKHR& candidate : surface_formats)
		{
			if (candidate.format == VK_FORMAT_B8G8R8A8_UNORM ||
				candidate.format == VK_FORMAT_R8G8B8A8_UNORM)
			{
				out = candidate;
				return true;
			}
		}
		out = chosen;
		return true;
	}

	VkCompositeAlphaFlagBitsKHR DeviceResources::choose_composite_alpha(
		const VkSurfaceCapabilitiesKHR& capabilities) const
	{
		if ((capabilities.supportedCompositeAlpha &
			VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) != 0u)
		{
			return VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
		}
		const VkCompositeAlphaFlagBitsKHR fallbacks[] = {
			VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,
			VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
			VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR,
		};
		for (const VkCompositeAlphaFlagBitsKHR flag : fallbacks)
		{
			if ((capabilities.supportedCompositeAlpha & flag) != 0u)
			{
				return flag;
			}
		}
		return VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
	}

	void DeviceResources::create_present_semaphores(size_t count)
	{
		// ONE PER IMAGE, NOT ONE PER FRAME IN FLIGHT. A semaphore a present is
		// waiting on may not be reused until that present has finished with it,
		// and the presentation engine - not this file - decides which image
		// comes back when. Indexing by the acquired image is the only version
		// of this that is correct rather than usually correct.
		VkDevice device = this->owner_->device;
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
	}

	bool DeviceResources::create_swapchain()
	{
		VkDevice device = this->owner_->device;
		VkSwapchainKHR previous = this->swapchain_;
		const bool allow_recovery =
			!this->recovering_device_ && !this->creating_device_;

		VkSurfaceCapabilitiesKHR capabilities = {};
		const VkResult caps_result = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
			this->owner_->physical_device, this->surface_, &capabilities);
		if ((caps_result == VK_ERROR_DEVICE_LOST ||
				caps_result == VK_ERROR_SURFACE_LOST_KHR) &&
			allow_recovery)
		{
			this->destroy_swapchain();
			return false;
		}
		check_vk(caps_result, "This window's Vulkan surface could not be described");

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

		VkSurfaceFormatKHR chosen = {};
		if (!this->choose_swapchain_format(chosen, allow_recovery))
		{
			this->destroy_swapchain();
			return false;
		}
		const VkCompositeAlphaFlagBitsKHR composite_alpha =
			this->choose_composite_alpha(capabilities);

		uint32_t images = capabilities.minImageCount + 1;
		if (capabilities.maxImageCount > 0u &&
			images > capabilities.maxImageCount)
		{
			images = capabilities.maxImageCount;
		}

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
		// choose_present_mode. FIFO is vsync-locked, the same answer the
		// Direct3D 11 backend gives by presenting with a sync interval of 1.
		VkPresentModeKHR present_mode = VK_PRESENT_MODE_FIFO_KHR;
		if (!this->choose_present_mode(present_mode, allow_recovery))
		{
			this->destroy_swapchain();
			return false;
		}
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

		if ((created == VK_ERROR_DEVICE_LOST ||
				created == VK_ERROR_SURFACE_LOST_KHR) &&
			allow_recovery)
		{
			return false;
		}
		check_vk(created, "The swapchain could not be created");

		this->swapchain_ = fresh;
		this->swapchain_format_ = chosen.format;
		this->swapchain_extent_ = extent;

		try
		{
			uint32_t count = 0;
			check_vk(vkGetSwapchainImagesKHR(device, this->swapchain_, &count,
				nullptr), "The swapchain's images could not be listed");
			this->swapchain_images_.resize(count);
			check_vk(vkGetSwapchainImagesKHR(device, this->swapchain_, &count,
				this->swapchain_images_.data()),
				"The swapchain's images could not be listed");
			this->swapchain_images_.resize(count);

			this->create_present_semaphores(count);
			this->present_mode_ = present_mode;
			this->present_mode_stale_ = false;
		}
		catch (...)
		{
			this->destroy_swapchain();
			throw;
		}

		return true;
	}

	bool DeviceResources::choose_present_mode(VkPresentModeKHR& out,
		bool allow_recovery) const
	{
		if (this->vsync_)
		{
			out = VK_PRESENT_MODE_FIFO_KHR;
			return true;
		}

		uint32_t count = 0;
		const VkResult count_result = vkGetPhysicalDeviceSurfacePresentModesKHR(
			this->owner_->physical_device, this->surface_, &count, nullptr);
		if ((count_result == VK_ERROR_DEVICE_LOST ||
				count_result == VK_ERROR_SURFACE_LOST_KHR) &&
			allow_recovery)
		{
			return false;
		}
		check_vk(count_result,
			"This window's Vulkan present modes could not be listed");
		std::vector<VkPresentModeKHR> modes(count);
		if (count > 0u)
		{
			const VkResult list_result = vkGetPhysicalDeviceSurfacePresentModesKHR(
				this->owner_->physical_device, this->surface_, &count,
				modes.data());
			if ((list_result == VK_ERROR_DEVICE_LOST ||
					list_result == VK_ERROR_SURFACE_LOST_KHR) &&
				allow_recovery)
			{
				return false;
			}
			check_vk(list_result,
				"This window's Vulkan present modes could not be listed");
			modes.resize(count);
		}

		for (const VkPresentModeKHR wanted :
			{ VK_PRESENT_MODE_MAILBOX_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR })
		{
			if (std::find(modes.begin(), modes.end(), wanted) != modes.end())
			{
				out = wanted;
				return true;
			}
		}
		out = VK_PRESENT_MODE_FIFO_KHR;
		return true;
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

	DeviceResources::SurfaceAreaState DeviceResources::query_surface_area() const
	{
		if (!this->owner_ ||
			this->owner_->physical_device == VK_NULL_HANDLE ||
			this->surface_ == VK_NULL_HANDLE)
		{
			return SurfaceAreaState::zero;
		}

		VkSurfaceCapabilitiesKHR capabilities = {};
		const VkResult result = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
			this->owner_->physical_device, this->surface_, &capabilities);
		if (result == VK_ERROR_DEVICE_LOST ||
			result == VK_ERROR_SURFACE_LOST_KHR)
		{
			return SurfaceAreaState::lost;
		}
		check_vk(result, "This window's Vulkan surface could not be queried");

		// On Wayland a minimized surface may report currentExtent = UINT32_MAX
		// with maxImageExtent = {0, 0}.
		if (capabilities.currentExtent.width == extent_chosen_by_swapchain)
		{
			return (capabilities.maxImageExtent.width != 0u &&
					capabilities.maxImageExtent.height != 0u)
				? SurfaceAreaState::has_area
				: SurfaceAreaState::zero;
		}

		return (capabilities.currentExtent.width != 0u &&
				capabilities.currentExtent.height != 0u)
			? SurfaceAreaState::has_area
			: SurfaceAreaState::zero;
	}

	bool DeviceResources::surface_has_area() const noexcept
	{
		try
		{
			return this->query_surface_area() == SurfaceAreaState::has_area;
		}
		catch (...)
		{
			return false;
		}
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
		const VkResult idle = vkDeviceWaitIdle(this->owner_->device);
		if (idle == VK_ERROR_DEVICE_LOST)
		{
			this->handle_device_lost();
			return false;
		}
		check_vk(idle, "Waiting for the device before rebuilding the swapchain failed");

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
		this->present_mode_ = VK_PRESENT_MODE_FIFO_KHR;
		this->swapchain_format_ = VK_FORMAT_UNDEFINED;
		this->swapchain_extent_ = { 0, 0 };
	}

	void DeviceResources::create_window_size_dependent_resources()
	{
		const bool allow_recovery = !this->recovering_device_ && !this->creating_device_;

		// Nothing may be released while the GPU is still reading it, and the
		// colour target is the thing most likely to be.
		//
		// AND IT ANSWERS RATHER THAN THROWS: the device-lost branch is a few
		// lines below, this wait is the first thing to touch the device after
		// a removal, and a throw here unwinds out of a window procedure, which
		// the shell can only answer by closing the window.
		if (!this->try_wait_for_gpu())
		{
			if (!allow_recovery)
			{
				this->wait_for_gpu();
			}
			else
			{
				this->handle_device_lost();
				return;
			}
		}

		if (this->owner_ && this->owner_->device != VK_NULL_HANDLE)
		{
			// Stronger than the timeline wait above, and it has to be: a
			// present is queued work the timeline does not cover, and a
			// swapchain image it is still reading cannot be destroyed.
			const VkResult idle = vkDeviceWaitIdle(this->owner_->device);
			if (idle == VK_ERROR_DEVICE_LOST && allow_recovery)
			{
				this->handle_device_lost();
				return;
			}
			check_vk(idle, "Waiting for the device before resizing failed");
		}

		this->abandon_commands();
		this->destroy_colour_target();
		this->create_colour_target();

		// The second end of the recovery the paragraph above promises.
		// create_swapchain says why it answers.
		if (!this->create_swapchain())
		{
			if (!allow_recovery)
			{
				throw std::runtime_error(
					"Swapchain creation lost the Vulkan device during recovery.");
			}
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

		const Vector2I previous_size = this->output_size_;
		this->output_size_ = Vector2I(width, height);
		const VkImage previous_colour = this->colour_.target.image;
		try
		{
			this->create_window_size_dependent_resources();
		}
		catch (...)
		{
			// Restore previous output_size_ whenever the resize threw before
			// replacing the colour target (including early wait/idle throws).
			if (this->colour_.target.image == VK_NULL_HANDLE ||
				this->colour_.target.image == previous_colour)
			{
				this->output_size_ = previous_size;
			}
			throw;
		}
		return true;
	}

	void DeviceResources::handle_device_lost()
	{
		if (this->recovering_device_)
		{
			throw std::runtime_error(
				"Vulkan device was lost repeatedly during recovery.");
		}
		struct RecoveryGuard
		{
			bool& active;
			explicit RecoveryGuard(bool& flag) : active(flag) { active = true; }
			~RecoveryGuard() { active = false; }
		};
		const RecoveryGuard recovery_guard(this->recovering_device_);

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

		try
		{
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
		catch (...)
		{
			this->teardown_device();
			throw;
		}
	}

	// --- The frame's command buffer ------------------------------------------

	bool DeviceResources::try_commands(VkCommandBuffer& out)
	{
		out = VK_NULL_HANDLE;
		Frame* frame = &this->frame();

		if (!this->recording_ && this->submitted_)
		{
			// A SECOND OPENING IN ONE FRAME, WHICH IS NOT A BEGIN. The buffer
			// has been to the queue already and is not in the state
			// vkBeginCommandBuffer takes; only a pool reset puts it back there,
			// and a pool may not be reset while anything from it is still
			// executing.
			if (!this->wait_for_frame())
			{
				return false;
			}
			check_vk(vkResetCommandPool(this->owner_->device,
				frame->command_pool, 0),
				"The frame's command pool could not be reset");
			this->submitted_ = false;
		}

		if (!this->recording_)
		{
			VkCommandBufferBeginInfo begin = {};
			begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
			begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

			check_vk(vkBeginCommandBuffer(frame->commands, &begin),
				"The frame's command buffer could not be begun");
			this->recording_ = true;
		}

		out = frame->commands;
		return true;
	}

	VkCommandBuffer DeviceResources::commands()
	{
		VkCommandBuffer out = VK_NULL_HANDLE;
		if (!this->try_commands(out))
		{
			// Recovery rebuilt the device; open a fresh command buffer on it.
			Frame* frame = &this->frame();
			VkCommandBufferBeginInfo begin = {};
			begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
			begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
			check_vk(vkBeginCommandBuffer(frame->commands, &begin),
				"The frame's command buffer could not be begun");
			this->recording_ = true;
			out = frame->commands;
		}
		return out;
	}

	void DeviceResources::begin_debug_marker(const char* name)
	{
		if (!this->recording_ || !this->owner_ ||
			this->owner_->cmd_begin_debug_label == nullptr ||
			this->owner_->cmd_end_debug_label == nullptr)
		{
			return;
		}
		VkDebugUtilsLabelEXT label = {};
		label.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT;
		label.pLabelName = name != nullptr ? name : "";
		this->owner_->cmd_begin_debug_label(this->frame().commands, &label);
		++this->marker_depth_;
	}

	void DeviceResources::end_debug_marker()
	{
		if (!this->recording_ || !this->owner_ ||
			this->owner_->cmd_end_debug_label == nullptr ||
			this->marker_depth_ <= 0)
		{
			return;
		}
		this->owner_->cmd_end_debug_label(this->frame().commands);
		--this->marker_depth_;
	}

	void DeviceResources::set_debug_marker(const char* name)
	{
		if (!this->recording_ || !this->owner_ ||
			this->owner_->cmd_insert_debug_label == nullptr)
		{
			return;
		}
		VkDebugUtilsLabelEXT label = {};
		label.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT;
		label.pLabelName = name != nullptr ? name : "";
		this->owner_->cmd_insert_debug_label(this->frame().commands, &label);
	}

	bool DeviceResources::execute(VkSemaphore wait,
		VkPipelineStageFlags wait_stage, VkSemaphore signal)
	{
		if (!this->recording_)
		{
			return true;
		}

		Frame& frame = this->frame();

		while (this->marker_depth_ > 0)
		{
			if (this->owner_ && this->owner_->cmd_end_debug_label != nullptr)
			{
				this->owner_->cmd_end_debug_label(frame.commands);
			}
			--this->marker_depth_;
		}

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
		// throw below is a message.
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
		// Written after every submit rather than only at a present: a client
		// that draws, submits and never presents is not hypothetical, and
		// under signal-at-present it would reset a command pool the GPU was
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
		// still executing: begin_frame has run wait_for_frame, the resize
		// path a full device wait, and execute()'s failure paths run only
		// after recording/end or submit fails before advancing to a new frame.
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
		this->marker_depth_ = 0;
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
		// RECORDING THE WHOLE FRAME INTO ONE COMMAND BUFFER means
		// open_frame's clear is not executed until submit/present, so
		// abandon_commands must restore layout_submitted explicitly.
		//
		// AND THE SCENE TARGET THE SAME, for the same reason: a frame's clear
		// and its views' pass move it too, and missing it here is the hazard
		// above for the post stage's input.
		this->colour_.layout = this->colour_.layout_submitted;
		this->scene_.layout = this->scene_.layout_submitted;
	}

	// --- Presentation ---------------------------------------------------------

	void DeviceResources::present_without_swapchain()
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

		// Probe the surface for restore: restore may still arrive without a
		// size change (e.g. same pre-minimize size or during in_sizemove).
		// Surface or device loss must recover rather than strand presentation.
		const SurfaceAreaState area = this->query_surface_area();
		if (area == SurfaceAreaState::lost)
		{
			this->handle_device_lost();
			return;
		}
		if (area == SurfaceAreaState::has_area && !this->rebuild_swapchain())
		{
			return;
		}

		this->frame_index_ = (this->frame_index_ + 1) % frame_count;
	}

	bool DeviceResources::acquire_swapchain_image(uint32_t& image,
		bool& suboptimal)
	{
		suboptimal = false;
		if (this->present_mode_stale_)
		{
			if (!this->rebuild_swapchain())
			{
				return false;
			}
			if (this->swapchain_ == VK_NULL_HANDLE)
			{
				if (this->execute())
				{
					this->frame_index_ =
						(this->frame_index_ + 1) % frame_count;
				}
				return false;
			}
		}

		static constexpr int max_acquire_retries = 3;
		for (int attempt = 0; attempt <= max_acquire_retries; ++attempt)
		{
			Frame& current = this->frame();
			if (current.acquired == VK_NULL_HANDLE)
			{
				VkSemaphoreCreateInfo semaphore = {};
				semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
				check_vk(vkCreateSemaphore(this->owner_->device, &semaphore,
					nullptr, &current.acquired),
					"The acquire semaphore could not be recreated");
			}
			const VkResult acquired = vkAcquireNextImageKHR(
				this->owner_->device, this->swapchain_, UINT64_MAX,
				current.acquired, VK_NULL_HANDLE, &image);
			if (acquired == VK_SUCCESS)
			{
				return true;
			}
			if (acquired == VK_SUBOPTIMAL_KHR)
			{
				suboptimal = true;
				return true;
			}
			if (acquired == VK_ERROR_DEVICE_LOST ||
				acquired == VK_ERROR_SURFACE_LOST_KHR)
			{
				this->handle_device_lost();
				return false;
			}
			if (acquired == VK_ERROR_OUT_OF_DATE_KHR)
			{
				if (attempt == max_acquire_retries)
				{
					this->present_without_swapchain();
					return false;
				}
				if (!this->rebuild_swapchain())
				{
					return false;
				}
				if (this->swapchain_ == VK_NULL_HANDLE)
				{
					if (this->execute())
					{
						this->frame_index_ =
							(this->frame_index_ + 1) % frame_count;
					}
					return false;
				}
				continue;
			}
			check_vk(acquired, "No swapchain image could be acquired");
		}
		return false;
	}

	void DeviceResources::record_present_transfer(VkCommandBuffer commands,
		uint32_t image)
	{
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
		VkImageMemoryBarrier to_destination = vulkan_image_barrier(target,
			VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
		vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT,
			VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1,
			&to_destination);

		VkImageSubresourceLayers layers = {};
		layers.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
		layers.layerCount = 1;

		// A COPY WHEN THE TWO AGREE AND A BLIT WHEN THEY DO NOT, which is the
		// same distinction DXGI_SCALING_STRETCH makes for the Direct3D 11
		// backend and makes invisibly. They agree whenever the shell is
		// keeping up; the state where they do not is a drag-resize, which
		// renderer.h's back_buffer_size describes and which this backend can be
		// in for the same reason it can.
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

			vkCmdCopyImage(commands, this->colour_.target.image,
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

			vkCmdBlitImage(commands, this->colour_.target.image,
				VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, target,
				VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit,
				VK_FILTER_LINEAR);
		}

		VkImageMemoryBarrier to_present = vulkan_image_barrier(target,
			VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
			VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
		to_present.dstAccessMask = 0;
		vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT,
			VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, 1,
			&to_present);
	}

	void DeviceResources::present()
	{
		VkCommandBuffer commands = VK_NULL_HANDLE;
		if (!this->try_commands(commands))
		{
			return;
		}
		if (this->colour_.layout == VK_IMAGE_LAYOUT_UNDEFINED)
		{
			this->abandon_commands();
			return;
		}
		if (this->swapchain_ == VK_NULL_HANDLE)
		{
			this->present_without_swapchain();
			return;
		}

		uint32_t image = 0;
		bool suboptimal = false;
		if (!this->acquire_swapchain_image(image, suboptimal))
		{
			return;
		}

		Frame& current = this->frame();
		try
		{
			this->record_present_transfer(commands, image);

			// THE WAIT STAGE IS THE ONE THE to_destination BARRIER ABOVE NAMES AS
			// ITS SOURCE, and the argument for why is up there. Changing this one
			// without changing that one puts the transition back outside the
			// acquire's ordering.
			if (!this->execute(current.acquired, VK_PIPELINE_STAGE_TRANSFER_BIT,
				this->presentable_[static_cast<size_t>(image)]))
			{
				return;
			}
		}
		catch (...)
		{
			if (this->owner_ && this->owner_->device != VK_NULL_HANDLE)
			{
				VkDevice device = this->owner_->device;
				std::ignore = vkDeviceWaitIdle(device);
				try
				{
					this->abandon_commands();
				}
				catch (...)
				{
					// Do not mask the original submit failure or skip swapchain
					// and semaphore cleanup below.
				}
				this->destroy_swapchain();
				if (current.acquired != VK_NULL_HANDLE)
				{
					vkDestroySemaphore(device, current.acquired, nullptr);
					current.acquired = VK_NULL_HANDLE;
				}
				VkSemaphoreCreateInfo semaphore = {};
				semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
				VkSemaphore fresh = VK_NULL_HANDLE;
				if (vkCreateSemaphore(device, &semaphore, nullptr, &fresh) ==
					VK_SUCCESS)
				{
					current.acquired = fresh;
				}
			}
			throw;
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

		if (presented == VK_ERROR_DEVICE_LOST ||
			presented == VK_ERROR_SURFACE_LOST_KHR)
		{
			this->handle_device_lost();
			return;
		}
		if (suboptimal || presented == VK_ERROR_OUT_OF_DATE_KHR ||
			presented == VK_SUBOPTIMAL_KHR)
		{
			// Rebuilt for the next frame rather than for this one, which has
			// already been presented into an image the engine says is stale.
			if (!this->rebuild_swapchain())
			{
				return;
			}
		}
		else if (presented != VK_SUCCESS)
		{
			// presentable_[image] was already signaled by execute(); retire the
			// swapchain so a future acquire cannot reuse a signaled semaphore.
			if (this->owner_ && this->owner_->device != VK_NULL_HANDLE)
			{
				std::ignore = vkDeviceWaitIdle(this->owner_->device);
			}
			this->destroy_swapchain();
			check_vk(presented, "The frame could not be presented");
		}

		this->frame_index_ = (this->frame_index_ + 1) % frame_count;
	}

	// --- The timeline ---------------------------------------------------------

	bool DeviceResources::wait_for_frame()
	{
		const uint64_t target = this->frame().timeline_value;
		if (target == 0 || this->timeline_ == VK_NULL_HANDLE)
		{
			return true;
		}

		const VkResult result = this->wait_for_value(target);
		if (result == VK_ERROR_DEVICE_LOST)
		{
			this->handle_device_lost();
			return false;
		}
		check_vk(result,
			"The wait for this frame's previous pass did not finish");
		return true;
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

		VkCommandBuffer commands = VK_NULL_HANDLE;
		if (!this->try_commands(commands))
		{
			return;
		}
		transition_image(commands, target.target.image, target.layout, layout);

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
		// not grow again on the next sprite. GL similarly lets its vertex
		// store grow without overwriting memory a recorded draw points at.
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
			try
			{
				frame.descriptor_pools.push_back(fresh);
			}
			catch (...)
			{
				vkDestroyDescriptorPool(this->owner_->device, fresh, nullptr);
				throw;
			}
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
		// A SHORTCUT. The staging buffer above this call is a local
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
