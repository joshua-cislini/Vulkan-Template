/**
 * @file vulkan_utils.cpp
 * @brief Implementation of reusable Vulkan helper types, queries, and utilities.
 */
#include "vulkan_utils.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>

std::string_view vkResultToString(VkResult result) noexcept {
	switch(result) {
	case VK_SUCCESS:
		return "VK_SUCCESS";
	case VK_NOT_READY:
		return "VK_NOT_READY";
	case VK_TIMEOUT:
		return "VK_TIMEOUT";
	case VK_EVENT_SET:
		return "VK_EVENT_SET";
	case VK_EVENT_RESET:
		return "VK_EVENT_RESET";
	case VK_INCOMPLETE:
		return "VK_INCOMPLETE";
	case VK_SUBOPTIMAL_KHR:
		return "VK_SUBOPTIMAL_KHR";
	case VK_ERROR_OUT_OF_HOST_MEMORY:
		return "VK_ERROR_OUT_OF_HOST_MEMORY";
	case VK_ERROR_OUT_OF_DEVICE_MEMORY:
		return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
	case VK_ERROR_INITIALIZATION_FAILED:
		return "VK_ERROR_INITIALIZATION_FAILED";
	case VK_ERROR_DEVICE_LOST:
		return "VK_ERROR_DEVICE_LOST";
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
	case VK_ERROR_TOO_MANY_OBJECTS:
		return "VK_ERROR_TOO_MANY_OBJECTS";
	case VK_ERROR_FORMAT_NOT_SUPPORTED:
		return "VK_ERROR_FORMAT_NOT_SUPPORTED";
	case VK_ERROR_FRAGMENTED_POOL:
		return "VK_ERROR_FRAGMENTED_POOL";
	case VK_ERROR_SURFACE_LOST_KHR:
		return "VK_ERROR_SURFACE_LOST_KHR";
	case VK_ERROR_NATIVE_WINDOW_IN_USE_KHR:
		return "VK_ERROR_NATIVE_WINDOW_IN_USE_KHR";
	case VK_ERROR_OUT_OF_DATE_KHR:
		return "VK_ERROR_OUT_OF_DATE_KHR";
	case VK_ERROR_INCOMPATIBLE_DISPLAY_KHR:
		return "VK_ERROR_INCOMPATIBLE_DISPLAY_KHR";
	case VK_ERROR_VALIDATION_FAILED_EXT:
		return "VK_ERROR_VALIDATION_FAILED_EXT";
	default:
		return "VK_UNKNOWN_ERROR";
	}
}

void checkVkResult(VkResult result, std::string_view operation, std::source_location location) {
	if(result == VK_SUCCESS) {
		return;
	}

	const std::filesystem::path filePath(location.file_name());
	throw std::runtime_error(std::format("{} failed with {} ({}) at {}:{}", operation,
										 vkResultToString(result), static_cast<int>(result),
										 filePath.filename().string(), location.line()));
}

VkSurfaceFormatKHR chooseSwapSurfaceFormat(std::span<const VkSurfaceFormatKHR> availableFormats) {
	if(availableFormats.empty()) {
		throw std::runtime_error("No swap chain surface formats available");
	}

	// B8G8R8A8_SRGB with SRGB_NONLINEAR_KHR is the gold-standard sRGB desktop format:
	// the GPU automatically converts linear shader outputs to perceptual sRGB on write.
	for(const auto &availableFormat : availableFormats) {
		if(availableFormat.format == VK_FORMAT_B8G8R8A8_SRGB &&
		   availableFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
			return availableFormat;
		}
	}

	// Fallback: accept whatever format the platform surface offers first.
	return availableFormats.front();
}

VkPresentModeKHR chooseSwapPresentMode(std::span<const VkPresentModeKHR> availablePresentModes) {
	if(availablePresentModes.empty()) {
		throw std::runtime_error("No swap chain present modes available");
	}

	// MAILBOX gives tear-free triple buffering with minimal input latency because
	// queued frames are overwritten when a newer frame finishes rendering.
	for(const auto &availablePresentMode : availablePresentModes) {
		if(availablePresentMode == VK_PRESENT_MODE_MAILBOX_KHR) {
			return availablePresentMode;
		}
	}

	// FIFO (traditional V-Sync) is guaranteed to be supported by every Vulkan driver.
	return VK_PRESENT_MODE_FIFO_KHR;
}

VkExtent2D chooseSwapExtent(const VkSurfaceCapabilitiesKHR &capabilities, uint32_t framebufferWidth,
							uint32_t framebufferHeight) {
	// If currentExtent is NOT the special UINT32_MAX sentinel, the window system
	// dictates the exact swap chain pixel dimensions and we must match them.
	if(capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
		return capabilities.currentExtent;
	}

	// Otherwise, clamp the actual framebuffer pixel dimensions to the supported range.
	VkExtent2D actualExtent{
		.width = framebufferWidth,
		.height = framebufferHeight,
	};

	actualExtent.width = std::clamp(actualExtent.width, capabilities.minImageExtent.width,
									capabilities.maxImageExtent.width);
	actualExtent.height = std::clamp(actualExtent.height, capabilities.minImageExtent.height,
									 capabilities.maxImageExtent.height);

	return actualExtent;
}

std::filesystem::path resolveShaderPath(std::string_view filename,
										const std::filesystem::path &executableDir) {
	namespace fs = std::filesystem;

	const fs::path requested(filename);
	std::vector<fs::path> candidates;
	candidates.reserve(5);

	// 1. Direct path (absolute or relative to the current working directory).
	candidates.push_back(requested);

	// 2. Co-located next to the running executable (build/<mode>/bin/shaders/...).
	if(!executableDir.empty()) {
		candidates.push_back(executableDir / "shaders" / requested);
		candidates.push_back(executableDir / requested);
	}

	// 3. Relative to project root (`shaders/<name>.spv`, if placed there manually).
	candidates.push_back(fs::path("shaders") / requested);

	// 4. Exact shader output directory for the active build mode injected by Makefile.
#ifdef SHADER_OUT_DIR
	candidates.push_back(fs::path(SHADER_OUT_DIR) / requested);
#endif

	std::error_code ec;
	for(const auto &candidate : candidates) {
		if(fs::is_regular_file(candidate, ec)) {
			return candidate;
		}
	}

	std::string searched;
	for(size_t i = 0; i < candidates.size(); ++i) {
		if(i > 0) {
			searched += ", ";
		}
		searched += "'" + candidates[i].generic_string() + "'";
	}

	throw std::runtime_error(
		std::format("Could not locate shader file '{}'. Searched: {}", filename, searched));
}

std::vector<uint32_t> readSpirvFile(const std::filesystem::path &filepath) {
	// Open at the end (std::ios::ate) in binary mode so tellg() gives byte size immediately.
	std::ifstream file(filepath, std::ios::ate | std::ios::binary);
	if(!file.is_open()) {
		throw std::runtime_error(
			std::format("Failed to open SPIR-V file '{}'", filepath.generic_string()));
	}

	const std::ifstream::pos_type endPos = file.tellg();
	if(endPos <= 0) {
		throw std::runtime_error(
			std::format("SPIR-V file '{}' is empty", filepath.generic_string()));
	}

	const auto byteSize = static_cast<size_t>(endPos);
	if(byteSize % sizeof(uint32_t) != 0) {
		throw std::runtime_error(
			std::format("SPIR-V file '{}' size ({} bytes) is not a multiple of 4 bytes",
						filepath.generic_string(), byteSize));
	}

	// Reading directly into std::vector<uint32_t> guarantees proper 4-byte alignment
	// for VkShaderModuleCreateInfo::pCode without undefined pointer-cast aliasing.
	std::vector<uint32_t> buffer(byteSize / sizeof(uint32_t));
	file.seekg(0);
	file.read(reinterpret_cast<char *>(buffer.data()), static_cast<std::streamsize>(byteSize));
	if(!file) {
		throw std::runtime_error(
			std::format("Failed while reading SPIR-V file '{}'", filepath.generic_string()));
	}

	if(buffer.front() != SPIRV_MAGIC_NUMBER) {
		throw std::runtime_error(
			std::format("File '{}' is not valid SPIR-V (expected magic {:#010x}, got {:#010x})",
						filepath.generic_string(), SPIRV_MAGIC_NUMBER, buffer.front()));
	}

	return buffer;
}

VkShaderModule createShaderModule(VkDevice device, std::span<const uint32_t> code) {
	if(code.empty()) {
		throw std::runtime_error("Cannot create VkShaderModule from empty SPIR-V buffer");
	}

	// Note: codeSize is specified in BYTES, whereas pCode points to 32-bit SPIR-V words.
	const VkShaderModuleCreateInfo createInfo{
		.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
		.codeSize = code.size_bytes(),
		.pCode = code.data(),
	};

	VkShaderModule shaderModule = VK_NULL_HANDLE;
	checkVkResult(vkCreateShaderModule(device, &createInfo, nullptr, &shaderModule),
				  "vkCreateShaderModule");
	return shaderModule;
}

QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device, VkSurfaceKHR surface) {
	QueueFamilyIndices indices;

	uint32_t queueFamilyCount = 0;
	vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);
	if(queueFamilyCount == 0) {
		return indices;
	}

	std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
	vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies.data());

	// Walk all queue families. If a single family supports BOTH graphics and present,
	// we prefer picking it for both roles so the swap chain can use faster EXCLUSIVE sharing.
	for(uint32_t i = 0; i < queueFamilyCount; ++i) {
		const bool supportsGraphics = (queueFamilies[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0;

		VkBool32 supportsPresent = VK_FALSE;
		vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &supportsPresent);

		if(supportsGraphics && supportsPresent == VK_TRUE) {
			indices.graphicsFamily = i;
			indices.presentFamily = i;
			break;
		}

		if(supportsGraphics && !indices.graphicsFamily.has_value()) {
			indices.graphicsFamily = i;
		}
		if(supportsPresent == VK_TRUE && !indices.presentFamily.has_value()) {
			indices.presentFamily = i;
		}
	}

	return indices;
}

SwapChainSupportDetails querySwapChainSupport(VkPhysicalDevice device, VkSurfaceKHR surface) {
	SwapChainSupportDetails details;

	vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, surface, &details.capabilities);

	uint32_t formatCount = 0;
	vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount, nullptr);
	if(formatCount > 0) {
		details.formats.resize(formatCount);
		vkGetPhysicalDeviceSurfaceFormatsKHR(device, surface, &formatCount, details.formats.data());
	}

	uint32_t presentModeCount = 0;
	vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &presentModeCount, nullptr);
	if(presentModeCount > 0) {
		details.presentModes.resize(presentModeCount);
		vkGetPhysicalDeviceSurfacePresentModesKHR(device, surface, &presentModeCount,
												  details.presentModes.data());
	}

	return details;
}

uint32_t findMemoryType(VkPhysicalDevice physicalDevice, uint32_t typeFilter,
						VkMemoryPropertyFlags properties) {
	VkPhysicalDeviceMemoryProperties memProperties{};
	vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memProperties);

	for(uint32_t i = 0; i < memProperties.memoryTypeCount; ++i) {
		// Bit i of typeFilter is 1 when memory type i is compatible with the resource.
		const bool typeMatches = (typeFilter & (1u << i)) != 0;
		// Verify that every requested property flag (e.g. HOST_VISIBLE | HOST_COHERENT)
		// is present on this memory type.
		const bool propsMatch =
			(memProperties.memoryTypes[i].propertyFlags & properties) == properties;

		if(typeMatches && propsMatch) {
			return i;
		}
	}

	throw std::runtime_error("Failed to find suitable Vulkan memory type");
}

VkResult createDebugUtilsMessengerEXT(VkInstance instance,
									  const VkDebugUtilsMessengerCreateInfoEXT *pCreateInfo,
									  const VkAllocationCallbacks *pAllocator,
									  VkDebugUtilsMessengerEXT *pDebugMessenger) {
	// Look up the extension function pointer dynamically from the loaded VkInstance.
	auto func = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
		vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT"));
	if(func != nullptr) {
		return func(instance, pCreateInfo, pAllocator, pDebugMessenger);
	}
	return VK_ERROR_EXTENSION_NOT_PRESENT;
}

void destroyDebugUtilsMessengerEXT(VkInstance instance, VkDebugUtilsMessengerEXT debugMessenger,
								   const VkAllocationCallbacks *pAllocator) {
	auto func = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
		vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT"));
	if(func != nullptr) {
		func(instance, debugMessenger, pAllocator);
	}
}

void populateDebugMessengerCreateInfo(VkDebugUtilsMessengerCreateInfoEXT &createInfo,
									  PFN_vkDebugUtilsMessengerCallbackEXT callback) {
	createInfo = {
		.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
		.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
						   VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
		.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
					   VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
					   VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
		.pfnUserCallback = callback,
	};
}
