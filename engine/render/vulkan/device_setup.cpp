#include "engine/render/vulkan/device_setup.h"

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

		// THE FLOOR, AND IT IS THE HIGHEST OF THE FOUR BACKENDS.
		//
		// engine/render/d3d11/device_resources.cpp puts this engine's floor at
		// feature level 10.0, and the GL one at 3.3 core - 2010 hardware. This
		// is Vulkan 1.2 (2020), and the reason is one feature rather than a
		// wish: a timeline semaphore. That keeps synchronisation to one counter
		// and a value per frame slot instead of a lattice of binary semaphores
		// and fences (device_resources.h explains).
		//
		// IT IS NOT WHERE THE PLATFORM ARGUMENT LIVES, AND IT IS THE ONE NUMBER
		// THAT DECIDES WHICH PHONES THIS BACKEND CAN RUN ON. docs/port/
		// android.md wants this backend for Android, Linux and - through
		// MoltenVK - the Apple platforms. MoltenVK reports 1.2 and a desktop
		// driver has since 2020, so both of those clear it. ANDROID IS WHERE
		// THIS COSTS SOMETHING: Android 10 (2019) shipped 1.1, and 1.2 arrives
		// with the Android 12/13-era drivers, so a phone from 2019 does NOT
		// clear this floor - select_vulkan_physical_device below refuses it by
		// name and says which version it found. That is a deliberate price
		// rather than an oversight, and the alternative is spelt out so that
		// whoever pays it knows what they are buying: binary semaphores and
		// fences say the same thing as a timeline in three objects and two
		// rules, at the cost of replacing the single-counter synchronisation
		// here. If the tier a port targets turns out to include those devices,
		// that is the work - not a smaller edit here.
		const uint32_t min_api_version = VK_API_VERSION_1_2;

#if !defined(NDEBUG)
		// The validation layers' own words, forwarded without allocation.
		//
		// Vulkan reports validation diagnostics through a callback, and checks
		// strictly more than Direct3D's debug layer - every barrier, every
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
				if (std::strcmp(layer.layerName, name) == 0)
				{
					return true;
				}
			}
			return false;
		}
#endif
	}

	void create_vulkan_instance(VulkanDevice& owner, bool startup)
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

		std::vector<VkExtensionProperties> available_exts;
		uint32_t available_ext_count = 0u;
		if (vkEnumerateInstanceExtensionProperties(nullptr,
				&available_ext_count, nullptr) == VK_SUCCESS &&
			available_ext_count > 0u)
		{
			available_exts.resize(available_ext_count);
			if (vkEnumerateInstanceExtensionProperties(nullptr,
					&available_ext_count, available_exts.data()) != VK_SUCCESS)
			{
				available_exts.clear();
			}
		}

		auto has_instance_extension = [&](const char* name) -> bool
		{
			for (const VkExtensionProperties& ext : available_exts)
			{
				if (std::strcmp(ext.extensionName, name) == 0)
				{
					return true;
				}
			}
			return false;
		};

		auto add_extension_once = [&](const char* name)
		{
			for (const char* existing : extensions)
			{
				if (std::strcmp(existing, name) == 0)
				{
					return;
				}
			}
			extensions.push_back(name);
		};

#if defined(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME) && \
	defined(VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR)
		const bool portability_enumeration =
			has_instance_extension(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
		if (portability_enumeration)
		{
			add_extension_once(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
		}
#endif

		bool debug_utils_enabled =
			has_instance_extension(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
		if (debug_utils_enabled)
		{
			add_extension_once(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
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
		// Vulkan SDK), so this asks and carries on: a machine without them is
		// the normal case for a shipped build and is not a reason to refuse
		// to run.
		const bool validation =
			layer_available("VK_LAYER_KHRONOS_validation");
		if (validation)
		{
			layers.push_back("VK_LAYER_KHRONOS_validation");
			add_extension_once(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
			debug_utils_enabled = true;
		}
		else
		{
			report_diagnostic(
				"WARNING: Vulkan validation layers are not available\n");
		}
#endif

		VkInstanceCreateInfo description = {};
		description.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
#if defined(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME) && \
	defined(VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR)
		if (portability_enumeration)
		{
			description.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
		}
#endif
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
		{
			description.pNext = &messenger;
		}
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
		owner.instance = instance;

		if (debug_utils_enabled)
		{
			owner.cmd_begin_debug_label =
				reinterpret_cast<PFN_vkCmdBeginDebugUtilsLabelEXT>(
					vkGetInstanceProcAddr(owner.instance,
						"vkCmdBeginDebugUtilsLabelEXT"));
			owner.cmd_end_debug_label =
				reinterpret_cast<PFN_vkCmdEndDebugUtilsLabelEXT>(
					vkGetInstanceProcAddr(owner.instance,
						"vkCmdEndDebugUtilsLabelEXT"));
			owner.cmd_insert_debug_label =
				reinterpret_cast<PFN_vkCmdInsertDebugUtilsLabelEXT>(
					vkGetInstanceProcAddr(owner.instance,
						"vkCmdInsertDebugUtilsLabelEXT"));
		}

#if !defined(NDEBUG)
		if (validation)
		{
			PFN_vkCreateDebugUtilsMessengerEXT create =
				reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
					vkGetInstanceProcAddr(owner.instance,
						"vkCreateDebugUtilsMessengerEXT"));

			// Optional, so a refusal is not an error: validation still
			// reports through the instance's own pNext messenger. Only a
			// messenger that was made is kept for ~VulkanDevice to destroy.
			if (create != nullptr)
			{
				VkDebugUtilsMessengerEXT made = VK_NULL_HANDLE;
				if (create(owner.instance, &messenger, nullptr,
					&made) == VK_SUCCESS)
				{
					owner.messenger = made;
				}
			}
		}
#endif
	}

	void select_vulkan_physical_device(VulkanDevice& owner,
		VkSurfaceKHR surface, bool startup)
	{
		uint32_t count = 0;
		check_vk(vkEnumeratePhysicalDevices(owner.instance, &count,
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
		check_vk(vkEnumeratePhysicalDevices(owner.instance, &count,
			devices.data()),
			"The Vulkan devices on this machine could not be listed");

		// Prefer discrete GPUs, then integrated, virtual, other, and CPU ICDs
		// so software rasterizers never tie integrated hardware GPUs.
		int best_score = -1;
		VkResult presentation_error = VK_SUCCESS;
		VkResult extension_error = VK_SUCCESS;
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
					surface, &presents);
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
			const VkResult ext_count_result = vkEnumerateDeviceExtensionProperties(
				candidate, nullptr, &ext_count, nullptr);
			if (ext_count_result != VK_SUCCESS)
			{
				if (extension_error == VK_SUCCESS)
				{
					extension_error = ext_count_result;
				}
			}
			else if (ext_count > 0u)
			{
				std::vector<VkExtensionProperties> device_exts(ext_count);
				const VkResult ext_list_result = vkEnumerateDeviceExtensionProperties(
					candidate, nullptr, &ext_count, device_exts.data());
				if (ext_list_result != VK_SUCCESS)
				{
					if (extension_error == VK_SUCCESS)
					{
						extension_error = ext_list_result;
					}
				}
				else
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

			int score = 1;
			switch (properties.deviceType)
			{
			case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
				score = 4;
				break;
			case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
				score = 3;
				break;
			case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
				score = 2;
				break;
			case VK_PHYSICAL_DEVICE_TYPE_CPU:
				score = 0;
				break;
			default:
				score = 1;
				break;
			}
			if (score <= best_score)
			{
				continue;
			}

			best_score = score;
			owner.physical_device = candidate;
			owner.queue_family = chosen_family;
			owner.block_compression =
				features.features.textureCompressionBC == VK_TRUE;
			owner.portability_subset = has_portability_subset;
			owner.uniform_alignment = std::max<VkDeviceSize>(
				properties.limits.minUniformBufferOffsetAlignment,
				sizeof(float) * 4);
		}

		if (owner.physical_device == VK_NULL_HANDLE)
		{
			check_vk(presentation_error,
				"The Vulkan device's presentation support could not be queried");
			check_vk(extension_error,
				"The Vulkan device's extensions could not be queried");
			refuse_device_requirement(startup, "No Vulkan device on this machine can run "
				"this backend:" + refusals);
		}

		vkGetPhysicalDeviceMemoryProperties(owner.physical_device,
			&owner.memory_properties);
	}

	void create_vulkan_logical_device(VulkanDevice& owner)
	{
		const float priority = 1.0f;

		// ONE QUEUE, AND THE SEAM IS WHY. The parallelism axis is views and a
		// view's recording is memory (backend.h), so nothing here ever submits
		// from two threads - which means a second queue would be a second thing
		// to synchronise for no work it could do in parallel (T1).
		VkDeviceQueueCreateInfo queue = {};
		queue.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
		queue.queueFamilyIndex = owner.queue_family;
		queue.queueCount = 1;
		queue.pQueuePriorities = &priority;

		std::vector<const char*> extensions;
		extensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
		if (owner.portability_subset)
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
			owner.block_compression ? VK_TRUE : VK_FALSE;

		VkDeviceCreateInfo description = {};
		description.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
		description.pNext = &features;
		description.queueCreateInfoCount = 1;
		description.pQueueCreateInfos = &queue;
		description.enabledExtensionCount =
			static_cast<uint32_t>(extensions.size());
		description.ppEnabledExtensionNames = extensions.data();

		VkDevice made = VK_NULL_HANDLE;
		check_vk(vkCreateDevice(owner.physical_device, &description,
			nullptr, &made),
			"This Vulkan device would not be created");
		owner.device = made;

		vkGetDeviceQueue(owner.device, owner.queue_family, 0,
			&owner.queue);
	}
}
