#pragma once

#if defined(_WIN32) && !defined(LABRADOR_WINDOW_SDL3)
// Before <vulkan/vulkan.h>, because that header pulls in vulkan_win32.h only
// when this is defined and the Win32 surface entry points come with it.
#ifndef VK_USE_PLATFORM_WIN32_KHR
#define VK_USE_PLATFORM_WIN32_KHR
#endif
#include <Windows.h>
#endif

#include <vulkan/vulkan.h>

#include <cstdint>
#include <memory>
#include <string>

namespace labrador
{
	// The name of a VkResult, for a throw that has to say what went wrong (T6).
	// A result this backend cannot produce comes back as its number.
	std::string vk_result_name(VkResult result);

	// Throws std::runtime_error naming `what` and the result. `what` is the
	// call in the engine's words rather than the API's: "the swapchain could
	// not be created", not "vkCreateSwapchainKHR".
	void check_vk(VkResult result, const char* what);

	// Told when the device goes away and comes back.
	//
	// Named VulkanDeviceNotify rather than DeviceNotify, which is the seam's
	// (engine/render/renderer.h) and is what a game implements. Renderer::Impl
	// implements this one and forwards; nothing outside this folder sees it.
	class VulkanDeviceNotify
	{
	public:
		virtual void on_device_lost() = 0;
		virtual void on_device_restored() = 0;

	protected:
		~VulkanDeviceNotify() = default;
	};

	// The instance and the device, REFCOUNTED, and the refcount is the whole
	// reason this is a type rather than four members of DeviceResources.
	//
	// render_resources.h states as a term of the seam that a RenderResources
	// outlives the Renderer it was filled against, and that nothing in it
	// needs the renderer to still be alive. A VkImage is a handle with no
	// reference in it, and vkDestroyImage takes the VkDevice as its first
	// argument. A texture destroyed after the device would be a call into a
	// device that has gone, which is the one shape of undefined behaviour this
	// API gives no diagnostic for.
	//
	// So the reference is supplied here by hand: every VulkanTexture holds a
	// shared_ptr to this, and the device and the instance outlive the last
	// thing that names them. It costs one atomic per texture per load and
	// nothing at all per draw.
	// Read-back also retains its creating generation until its local buffer
	// is released, including when recovery replaces DeviceResources' owner.
	class VulkanDevice
	{
	public:
		VulkanDevice() = default;
		~VulkanDevice();

		VulkanDevice(const VulkanDevice&) = delete;
		VulkanDevice& operator=(const VulkanDevice&) = delete;

		VkInstance instance = VK_NULL_HANDLE;
		VkDebugUtilsMessengerEXT messenger = VK_NULL_HANDLE;
		PFN_vkCmdBeginDebugUtilsLabelEXT cmd_begin_debug_label = nullptr;
		PFN_vkCmdEndDebugUtilsLabelEXT cmd_end_debug_label = nullptr;
		PFN_vkCmdInsertDebugUtilsLabelEXT cmd_insert_debug_label = nullptr;
		VkPhysicalDevice physical_device = VK_NULL_HANDLE;
		VkDevice device = VK_NULL_HANDLE;
		VkQueue queue = VK_NULL_HANDLE;
		uint32_t queue_family = 0;

		// Read once at device creation, because every allocation below asks
		// them and asking the driver is a call.
		VkPhysicalDeviceMemoryProperties memory_properties = {};

		// The transform slot stride: at least the driver's required uniform-buffer
		// offset alignment and at least the four-float payload. The payload floor
		// keeps adjacent slots from overlapping when the device alignment is smaller.
		// The transform ring pads to this; a sixteen-byte transform can therefore
		// occupy a larger slot.
		VkDeviceSize uniform_alignment = 16;

		// Whether this device takes BC1/2/3. Asked at selection rather than at
		// the first texture, so a refusal can name the whole content set:
		// compressed art is the common case and every font atlas is block
		// compressed (engine/render/texture_format.h).
		bool block_compression = false;
		bool portability_subset = false;

		// The index of a memory type that is in `allowed` and has every bit of
		// `wanted`. Throws std::runtime_error naming `what` when there is none,
		// which is a device that cannot hold the thing being made rather than a
		// mistake at the call site.
		uint32_t memory_type(uint32_t allowed, VkMemoryPropertyFlags wanted,
			const char* what) const;
	};

	// A buffer and the memory under it, which this API never pairs for you.
	//
	// Every other backend's buffer carries its own allocation - a GL buffer's
	// store is glBufferData, D3D11's is ID3D11Buffer - and here they are two
	// objects with two lifetimes. Pairing them in one struct is what stops the
	// second from being forgotten.
	struct VulkanBuffer
	{
		VkBuffer buffer = VK_NULL_HANDLE;
		VkDeviceMemory memory = VK_NULL_HANDLE;
		VkDeviceSize bytes = 0;

		// Non-null only for the host-visible ones, which are mapped once at
		// creation and never unmapped - the documented way to write from the
		// CPU without a per-frame map/unmap pair.
		void* mapped = nullptr;
	};

	VulkanBuffer create_vulkan_buffer(const VulkanDevice& owner,
		VkDeviceSize bytes, VkBufferUsageFlags usage,
		VkMemoryPropertyFlags memory, const char* what);

	void destroy_vulkan_buffer(VkDevice device, VulkanBuffer& buffer);

	// Device-local 2D image with its view and compatible framebuffer.
	struct VulkanImageTarget
	{
		VkImage image = VK_NULL_HANDLE;
		VkDeviceMemory memory = VK_NULL_HANDLE;
		VkImageView view = VK_NULL_HANDLE;
		VkFramebuffer framebuffer = VK_NULL_HANDLE;
	};

	VulkanImageTarget create_vulkan_image_target(const VulkanDevice& owner,
		VkRenderPass render_pass, VkFormat format, VkExtent2D extent,
		VkImageUsageFlags usage, const char* what);

	void destroy_vulkan_image_target(VkDevice device, VulkanImageTarget& target);

	// Builds one colour-aspect image memory barrier using the shared access
	// masks for `from` and `to`.
	VkImageMemoryBarrier vulkan_image_barrier(VkImage image,
		VkImageLayout from, VkImageLayout to);

	// Records one colour-aspect layout transition using the shared stage and
	// access masks for `old_layout` and `new_layout`.
	void transition_image(VkCommandBuffer commands, VkImage image,
		VkImageLayout old_layout, VkImageLayout new_layout);

	// A VulkanBuffer for one operation - a staging or read-back copy - that
	// releases itself on every way out, through the device that made it. It
	// holds that device's shared owner, so a recovery that replaces the
	// renderer's device before the operation ends cannot strand the buffer on
	// a handle that has gone. Long-lived buffers stay plain VulkanBuffer
	// members, released where their owner releases its device.
	class ScopedVulkanBuffer
	{
	public:
		// Throws what create_vulkan_buffer throws, having released anything
		// it made.
		ScopedVulkanBuffer(std::shared_ptr<VulkanDevice> owner,
			VkDeviceSize bytes, VkBufferUsageFlags usage,
			VkMemoryPropertyFlags memory, const char* what);
		~ScopedVulkanBuffer();

		ScopedVulkanBuffer(const ScopedVulkanBuffer&) = delete;
		ScopedVulkanBuffer& operator=(const ScopedVulkanBuffer&) = delete;
		ScopedVulkanBuffer(ScopedVulkanBuffer&&) = delete;
		ScopedVulkanBuffer& operator=(ScopedVulkanBuffer&&) = delete;

		const VulkanBuffer& buffer() const { return this->buffer_; }

	private:
		std::shared_ptr<VulkanDevice> owner_;
		VulkanBuffer buffer_;
	};
}
