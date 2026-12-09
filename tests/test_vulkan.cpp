/**
 * @file test_vulkan.cpp
 * @brief Unit and headless integration tests for Vulkan utilities, shaders, and driver setup.
 *
 * Notice that this file links directly against `src/vulkan_utils.cpp` and
 * `src/vulkan_app.cpp` (while `src/main.cpp` is excluded automatically by the
 * Makefile). Pure unit tests run everywhere without a GPU; hardware/driver
 * integration tests gracefully skip if running in a headless environment with no
 * Vulkan ICD available.
 */
#include "test_framework.hpp"
#include "vulkan_utils.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <format>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

// Helper to enable VK_KHR_portability_enumeration when running on MoltenVK/macOS.
void enablePortabilityIfAvailable(VkInstanceCreateInfo &createInfo,
								  std::vector<const char *> &extensions) {
	uint32_t count = 0;
	vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr);
	if(count == 0) {
		return;
	}

	std::vector<VkExtensionProperties> available(count);
	vkEnumerateInstanceExtensionProperties(nullptr, &count, available.data());

	for(const auto &ext : available) {
		if(std::strcmp(ext.extensionName, "VK_KHR_portability_enumeration") == 0) {
			extensions.push_back("VK_KHR_portability_enumeration");
			createInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
			createInfo.ppEnabledExtensionNames = extensions.data();
#ifdef VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR
			createInfo.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
#else
			createInfo.flags |= 0x00000001u;
#endif
			break;
		}
	}
}

// =============================================================================
//  Pure Unit Tests (No GPU / Display Required)
// =============================================================================

void testVkResultToString() {
	CHECK(vkResultToString(VK_SUCCESS) == "VK_SUCCESS");
	CHECK(vkResultToString(VK_ERROR_OUT_OF_DATE_KHR) == "VK_ERROR_OUT_OF_DATE_KHR");
	CHECK(vkResultToString(VK_SUBOPTIMAL_KHR) == "VK_SUBOPTIMAL_KHR");
	CHECK_NO_THROW(checkVkResult(VK_SUCCESS, "noop"));
	CHECK_THROWS(checkVkResult(VK_ERROR_INITIALIZATION_FAILED, "simulatedInit"));
}

void testQueueFamilyIndices() {
	QueueFamilyIndices indices;
	CHECK(!indices.isComplete());

	indices.graphicsFamily = 0;
	CHECK(!indices.isComplete());

	indices.presentFamily = 0;
	CHECK(indices.isComplete());
}

void testChooseSwapSurfaceFormat() {
	const std::array<VkSurfaceFormatKHR, 2> formats = {{
		{.format = VK_FORMAT_R8G8B8A8_UNORM, .colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR},
		{.format = VK_FORMAT_B8G8R8A8_SRGB, .colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR},
	}};

	const VkSurfaceFormatKHR chosen = chooseSwapSurfaceFormat(formats);
	CHECK_EQ(VK_FORMAT_B8G8R8A8_SRGB, chosen.format);
	CHECK_EQ(VK_COLOR_SPACE_SRGB_NONLINEAR_KHR, chosen.colorSpace);

	const std::array<VkSurfaceFormatKHR, 1> fallbackOnly = {{
		{.format = VK_FORMAT_R8G8B8A8_UNORM, .colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR},
	}};
	CHECK_EQ(VK_FORMAT_R8G8B8A8_UNORM, chooseSwapSurfaceFormat(fallbackOnly).format);

	const std::vector<VkSurfaceFormatKHR> empty;
	CHECK_THROWS(chooseSwapSurfaceFormat(empty));
}

void testChooseSwapPresentMode() {
	const std::array<VkPresentModeKHR, 2> withMailbox = {
		VK_PRESENT_MODE_FIFO_KHR,
		VK_PRESENT_MODE_MAILBOX_KHR,
	};
	CHECK_EQ(VK_PRESENT_MODE_MAILBOX_KHR, chooseSwapPresentMode(withMailbox));

	const std::array<VkPresentModeKHR, 1> fifoOnly = {VK_PRESENT_MODE_FIFO_KHR};
	CHECK_EQ(VK_PRESENT_MODE_FIFO_KHR, chooseSwapPresentMode(fifoOnly));

	const std::vector<VkPresentModeKHR> empty;
	CHECK_THROWS(chooseSwapPresentMode(empty));
}

void testChooseSwapExtent() {
	VkSurfaceCapabilitiesKHR fixedCaps{};
	fixedCaps.currentExtent = {.width = 1280, .height = 720};
	fixedCaps.minImageExtent = {.width = 1, .height = 1};
	fixedCaps.maxImageExtent = {.width = 4096, .height = 4096};

	const VkExtent2D fixedExtent = chooseSwapExtent(fixedCaps, 800, 600);
	CHECK_EQ(1280u, fixedExtent.width);
	CHECK_EQ(720u, fixedExtent.height);

	VkSurfaceCapabilitiesKHR flexibleCaps{};
	flexibleCaps.currentExtent = {
		.width = std::numeric_limits<uint32_t>::max(),
		.height = std::numeric_limits<uint32_t>::max(),
	};
	flexibleCaps.minImageExtent = {.width = 320, .height = 240};
	flexibleCaps.maxImageExtent = {.width = 1920, .height = 1080};

	const VkExtent2D clamped = chooseSwapExtent(flexibleCaps, 100, 3000);
	CHECK_EQ(320u, clamped.width);
	CHECK_EQ(1080u, clamped.height);
}

void testSpirvShaderLoading() {
	for(const std::string_view shaderName : {"triangle.vert.spv", "triangle.frag.spv"}) {
		const std::filesystem::path shaderPath = resolveShaderPath(shaderName);
		const std::vector<uint32_t> spirv = readSpirvFile(shaderPath);
		CHECK(!spirv.empty());
		CHECK_EQ(SPIRV_MAGIC_NUMBER, spirv.front());
	}

	CHECK_THROWS(resolveShaderPath("nonexistent_shader_12345.spv"));
	CHECK_THROWS(readSpirvFile("nonexistent_shader_12345.spv"));
}

// =============================================================================
//  Headless Vulkan & GLFW Integration Tests
// =============================================================================

void testGlfwVulkanSupport() {
	const int glfwOk = glfwInit();
	CHECK_EQ(GLFW_TRUE, glfwOk);

	if(glfwOk == GLFW_TRUE) {
		const int vkSupported = glfwVulkanSupported();
		if(vkSupported != GLFW_TRUE) {
			std::cout << "      [SKIP] glfwVulkanSupported() reported false "
						 "(no Vulkan loader or display found)\n";
		} else {
			CHECK_EQ(GLFW_TRUE, vkSupported);
		}
		glfwTerminate();
	}
}

void testVulkanInstanceLifecycle() {
	const VkApplicationInfo appInfo{
		.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
		.pApplicationName = "Vulkan C++ Test",
		.applicationVersion = VK_MAKE_VERSION(1, 0, 0),
		.pEngineName = "No Engine",
		.engineVersion = VK_MAKE_VERSION(1, 0, 0),
		.apiVersion = VK_API_VERSION_1_0,
	};

	std::vector<const char *> extensions;
	VkInstanceCreateInfo createInfo{
		.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
		.pApplicationInfo = &appInfo,
	};
	enablePortabilityIfAvailable(createInfo, extensions);

	VkInstance instance = VK_NULL_HANDLE;
	const VkResult result = vkCreateInstance(&createInfo, nullptr, &instance);
	if(result == VK_ERROR_INCOMPATIBLE_DRIVER) {
		std::cout << "      [SKIP] No compatible Vulkan driver/GPU available in this environment\n";
		return;
	}

	CHECK_EQ(VK_SUCCESS, result);
	CHECK_NE(static_cast<VkInstance>(VK_NULL_HANDLE), instance);

	if(instance != VK_NULL_HANDLE) {
		vkDestroyInstance(instance, nullptr);
	}
}

void testPhysicalDeviceEnumeration() {
	const VkApplicationInfo appInfo{
		.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
		.apiVersion = VK_API_VERSION_1_0,
	};

	std::vector<const char *> extensions;
	VkInstanceCreateInfo createInfo{
		.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
		.pApplicationInfo = &appInfo,
	};
	enablePortabilityIfAvailable(createInfo, extensions);

	VkInstance instance = VK_NULL_HANDLE;
	VkResult result = vkCreateInstance(&createInfo, nullptr, &instance);
	if(result == VK_ERROR_INCOMPATIBLE_DRIVER) {
		std::cout << "      [SKIP] No compatible Vulkan driver/GPU available in this environment\n";
		return;
	}
	CHECK_EQ(VK_SUCCESS, result);

	if(result == VK_SUCCESS) {
		uint32_t deviceCount = 0;
		result = vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);
		CHECK_EQ(VK_SUCCESS, result);

		if(deviceCount > 0) {
			std::vector<VkPhysicalDevice> devices(deviceCount);
			vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data());
			for(uint32_t i = 0; i < deviceCount; ++i) {
				VkPhysicalDeviceProperties props{};
				vkGetPhysicalDeviceProperties(devices[i], &props);
				std::cout << std::format("      Device {}: {} (Vulkan {}.{}.{})\n", i,
										 props.deviceName, VK_API_VERSION_MAJOR(props.apiVersion),
										 VK_API_VERSION_MINOR(props.apiVersion),
										 VK_API_VERSION_PATCH(props.apiVersion));
			}
		}
		vkDestroyInstance(instance, nullptr);
	}
}

} // namespace

int main() {
	RUN_TEST(testVkResultToString);
	RUN_TEST(testQueueFamilyIndices);
	RUN_TEST(testChooseSwapSurfaceFormat);
	RUN_TEST(testChooseSwapPresentMode);
	RUN_TEST(testChooseSwapExtent);
	RUN_TEST(testSpirvShaderLoading);
	RUN_TEST(testGlfwVulkanSupport);
	RUN_TEST(testVulkanInstanceLifecycle);
	RUN_TEST(testPhysicalDeviceEnumeration);
	return TEST_REPORT();
}
