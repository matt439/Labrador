#pragma once

#include "engine/render/vulkan/vulkan_device.h"

namespace labrador
{
	// Creates the Vulkan instance (and debug messenger in non-NDEBUG builds).
	void create_vulkan_instance(VulkanDevice& owner, bool startup);

	// Picks the physical device and graphics/present queue family for `surface`.
	void select_vulkan_physical_device(VulkanDevice& owner,
		VkSurfaceKHR surface, bool startup);

	// Creates the single-queue logical device and retrieves its queue handle.
	void create_vulkan_logical_device(VulkanDevice& owner);
}
