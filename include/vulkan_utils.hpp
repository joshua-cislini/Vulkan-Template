/**
 * @file vulkan_utils.hpp
 * @brief Reusable Vulkan helper types, queries, and Pragmatic C++23 utilities.
 *
 * This module encapsulates stateless, unit-testable Vulkan helpers modeled after
 * https://vulkan-tutorial.com/ so that `VulkanApp` stays clean and focused on
 * the rendering lifecycle, while every helper can also be tested headlessly in
 * `tests/test_vulkan.cpp`.
 *
 * Coding conventions (aligned with vulkan-tutorial.com):
 *   - Types / Structs:       PascalCase (QueueFamilyIndices, SwapChainSupportDetails)
 *   - Functions / Variables: camelCase  (findQueueFamilies, chooseSwapSurfaceFormat)
 *   - Constants / Macros:    UPPER_SNAKE_CASE (SPIRV_MAGIC_NUMBER)
 *   - Vulkan C API:          vkFunc, VkType, VK_ENUM_VALUE
 */
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <source_location>
#include <span>
#include <string_view>
#include <vector>

// Defining GLFW_INCLUDE_VULKAN instructs <GLFW/glfw3.h> to automatically include
// <vulkan/vulkan.h> and declare Vulkan window-surface helpers such as
// glfwCreateWindowSurface() and glfwGetRequiredInstanceExtensions().
#ifndef GLFW_INCLUDE_VULKAN
#define GLFW_INCLUDE_VULKAN
#endif
#include <GLFW/glfw3.h>

/**
 * Every valid SPIR-V shader binary begins with this 32-bit magic number
 * (in little-endian host order). Verifying it catches corrupted, empty, or
 * non-SPIR-V files immediately before passing bytecode to the Vulkan driver.
 */
inline constexpr uint32_t SPIRV_MAGIC_NUMBER = 0x07230203u;

/**
 * @brief Converts a `VkResult` status code into a human-readable identifier.
 *
 * @param result Vulkan API status code returned by a `vk*` call.
 * @return A static string view naming the status code (e.g. `"VK_SUCCESS"`).
 */
[[nodiscard]] std::string_view vkResultToString(VkResult result) noexcept;

/**
 * @brief Validates a `VkResult` and throws `std::runtime_error` on failure.
 *
 * Using C++20/23 `std::source_location`, error messages automatically include the
 * exact file name and line number of the failing Vulkan call without ugly macros.
 *
 * @param result    Return value from a Vulkan API call.
 * @param operation Short description of the call (e.g. `"vkCreateInstance"`).
 * @param location  Call-site location captured automatically by the compiler.
 */
void checkVkResult(VkResult result, std::string_view operation,
				   std::source_location location = std::source_location::current());

/**
 * @brief Holds the queue family indices required by our renderer.
 *
 * Vulkan groups GPU hardware queues into "families", where each family supports
 * specific command types (graphics, compute, transfer, sparse binding) and
 * optionally presentation to a window surface.
 *
 * `std::optional<uint32_t>` is ideal here because queue family index `0` is a
 * completely valid index—using a sentinel like `-1` would be error-prone.
 *
 * @see vulkan-tutorial.com: "Drawing a triangle -> Setup -> Physical devices and queue families"
 */
struct QueueFamilyIndices {
	std::optional<uint32_t> graphicsFamily;
	std::optional<uint32_t> presentFamily;

	/**
	 * @brief Returns true once both a graphics queue and a present queue are found.
	 *
	 * Note: On most desktop GPUs they end up being the same index (`0`), which is
	 * optimal, though Vulkan allows them to belong to separate queue families.
	 */
	[[nodiscard]] bool isComplete() const noexcept {
		return graphicsFamily.has_value() && presentFamily.has_value();
	}
};

/**
 * @brief Bundles swap chain capabilities queried for a physical device + surface pair.
 *
 * Just checking that a GPU supports `VK_KHR_swapchain` is not enough—we must also
 * verify that the swap chain is compatible with our specific `VkSurfaceKHR` by
 * ensuring at least one surface format and at least one presentation mode exist.
 *
 * @see vulkan-tutorial.com: "Drawing a triangle -> Presentation -> Swap chain"
 */
struct SwapChainSupportDetails {
	VkSurfaceCapabilitiesKHR capabilities{};
	std::vector<VkSurfaceFormatKHR> formats;
	std::vector<VkPresentModeKHR> presentModes;

	/** Returns true when at least one pixel format and presentation mode are supported. */
	[[nodiscard]] bool isAdequate() const noexcept {
		return !formats.empty() && !presentModes.empty();
	}
};

/**
 * @brief Selects the preferred color format and color space for the swap chain.
 *
 * Prefers `VK_FORMAT_B8G8R8A8_SRGB` paired with `VK_COLOR_SPACE_SRGB_NONLINEAR_KHR`,
 * because sRGB stores gamma-corrected values that look accurate to human eyes on
 * standard monitors. Falls back to the first available format otherwise.
 *
 * @throws std::runtime_error if @p availableFormats is empty.
 */
[[nodiscard]] VkSurfaceFormatKHR
chooseSwapSurfaceFormat(std::span<const VkSurfaceFormatKHR> availableFormats);

/**
 * @brief Selects the presentation mode (how rendered frames are queued to the screen).
 *
 * - `VK_PRESENT_MODE_MAILBOX_KHR` (triple-buffering): low latency with no tearing;
 *   if the queue is full, newer frames simply replace older queued ones.
 * - `VK_PRESENT_MODE_FIFO_KHR` (V-Sync): guaranteed by the Vulkan spec to exist on
 *   every compliant device; ideal fallback (especially on laptops/mobile to save power).
 *
 * @throws std::runtime_error if @p availablePresentModes is empty.
 */
[[nodiscard]] VkPresentModeKHR
chooseSwapPresentMode(std::span<const VkPresentModeKHR> availablePresentModes);

/**
 * @brief Determines the pixel resolution of the swap chain images.
 *
 * Usually `capabilities.currentExtent` already matches the window's framebuffer size.
 * However, some window managers (such as Wayland or certain macOS/HiDPI setups) set
 * `currentExtent.width == UINT32_MAX` to indicate that we can pick any extent
 * clamped between `minImageExtent` and `maxImageExtent`.
 *
 * Note: GLFW separates screen coordinates (used by `glfwCreateWindow`) from raw
 * pixel coordinates (returned by `glfwGetFramebufferSize`) on Retina/HiDPI displays!
 */
[[nodiscard]] VkExtent2D chooseSwapExtent(const VkSurfaceCapabilitiesKHR &capabilities,
										  uint32_t framebufferWidth, uint32_t framebufferHeight);

/**
 * @brief Searches common project & build directories for a compiled `.spv` shader.
 *
 * Candidate lookup order:
 *   1. Exact @p filename (if already an existing absolute or relative path).
 *   2. `<executableDir>/shaders/<filename>` and `<executableDir>/<filename>`
 *      (works when launched via `make run`, VS Code F5, or double-clicking the exe).
 *   3. `shaders/<filename>` (relative to current working directory).
 *   4. `<SHADER_OUT_DIR>/<filename>` (injected by the Makefile for the active mode).
 *
 * @throws std::runtime_error listing all searched paths if the file cannot be found.
 */
[[nodiscard]] std::filesystem::path
resolveShaderPath(std::string_view filename, const std::filesystem::path &executableDir = {});

/**
 * @brief Reads a compiled SPIR-V binary into a 4-byte-aligned `uint32_t` buffer.
 *
 * Unlike reading into `std::vector<char>` (which only guarantees 1-byte alignment and
 * requires an unsafe `reinterpret_cast<const uint32_t*>`), reading directly into
 * `std::vector<uint32_t>` guarantees the 4-byte alignment required by
 * `VkShaderModuleCreateInfo::pCode`. Also verifies `byteSize % 4 == 0` and checks
 * `SPIRV_MAGIC_NUMBER` (`0x07230203`).
 *
 * @throws std::runtime_error if the file cannot be opened, is empty, is misaligned,
 *         or does not start with `SPIRV_MAGIC_NUMBER`.
 */
[[nodiscard]] std::vector<uint32_t> readSpirvFile(const std::filesystem::path &filepath);

/**
 * @brief Wraps raw SPIR-V bytecode into a driver-owned `VkShaderModule`.
 *
 * Note: `VkShaderModule` is only needed while building the `VkPipeline`. Once
 * `vkCreateGraphicsPipelines` completes, the module can (and should) be destroyed
 * immediately with `vkDestroyShaderModule`.
 *
 * @throws std::runtime_error if `vkCreateShaderModule` fails.
 */
[[nodiscard]] VkShaderModule createShaderModule(VkDevice device, std::span<const uint32_t> code);

/**
 * @brief Queries queue families on @p device for graphics and presentation support.
 *
 * Prefers selecting a single queue family that supports BOTH graphics and present
 * when available, avoiding `VK_SHARING_MODE_CONCURRENT` overhead on the swap chain.
 */
[[nodiscard]] QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device, VkSurfaceKHR surface);

/**
 * @brief Queries surface capabilities, formats, and present modes for @p device.
 */
[[nodiscard]] SwapChainSupportDetails querySwapChainSupport(VkPhysicalDevice device,
															VkSurfaceKHR surface);

/**
 * @brief Finds a GPU memory heap matching both @p typeFilter and @p properties.
 *
 * Used when allocating GPU memory for vertex, index, uniform, and staging buffers
 * or texture images (e.g. `VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
 * VK_MEMORY_PROPERTY_HOST_COHERENT_BIT` for CPU-writable staging/uniform buffers,
 * or `VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT` for fast GPU-only buffers).
 *
 * @see vulkan-tutorial.com: "Vertex buffers -> Vertex buffer creation"
 * @throws std::runtime_error if no suitable memory type is found.
 */
[[nodiscard]] uint32_t findMemoryType(VkPhysicalDevice physicalDevice, uint32_t typeFilter,
									  VkMemoryPropertyFlags properties);

/**
 * @brief Proxy loader for `vkCreateDebugUtilsMessengerEXT` (`VK_EXT_debug_utils`).
 *
 * Because `VK_EXT_debug_utils` is an instance extension rather than core Vulkan 1.0,
 * its function pointers are not statically exported by the Vulkan loader and must be
 * looked up dynamically at runtime with `vkGetInstanceProcAddr()`.
 */
VkResult createDebugUtilsMessengerEXT(VkInstance instance,
									  const VkDebugUtilsMessengerCreateInfoEXT *pCreateInfo,
									  const VkAllocationCallbacks *pAllocator,
									  VkDebugUtilsMessengerEXT *pDebugMessenger);

/**
 * @brief Proxy loader for `vkDestroyDebugUtilsMessengerEXT` (`VK_EXT_debug_utils`).
 */
void destroyDebugUtilsMessengerEXT(VkInstance instance, VkDebugUtilsMessengerEXT debugMessenger,
								   const VkAllocationCallbacks *pAllocator);

/**
 * @brief Populates a `VkDebugUtilsMessengerCreateInfoEXT` struct.
 *
 * Extracted as a standalone helper (matching vulkan-tutorial.com) so the exact
 * same configuration can be passed BOTH:
 *   1. Into `VkInstanceCreateInfo::pNext` (to catch bugs inside `vkCreateInstance`
 *      and `vkDestroyInstance` themselves), AND
 *   2. To `createDebugUtilsMessengerEXT()` for the lifetime of the application.
 */
void populateDebugMessengerCreateInfo(VkDebugUtilsMessengerCreateInfoEXT &createInfo,
									  PFN_vkDebugUtilsMessengerCallbackEXT callback);
