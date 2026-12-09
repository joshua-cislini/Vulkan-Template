/**
 * @file vulkan_app.hpp
 * @brief Starter Vulkan application class and configuration (Pragmatic C++23).
 *
 * Follows the class layout, lifecycle phases, and naming conventions from
 * https://vulkan-tutorial.com/ ("Base code" through "Swap chain recreation"),
 * upgraded with Pragmatic C++23 features:
 *   - Designated initializers and an owning `AppConfig` configuration struct.
 *   - Exception-based error handling (`run()` throws `std::runtime_error` on
 *     fatal errors, matching vulkan-tutorial.com) paired with deterministic RAII
 *     (`~VulkanApp()` calls idempotent `cleanup()` so partial-init failures
 *     never leak Vulkan or GLFW handles).
 *   - Standard containers (`std::vector`, `std::array`) and `std::string`.
 *   - Fix for `VUID-vkQueueSubmit-pSignalSemaphores-00067`: `renderFinishedSemaphores`
 *     is sized per swapchain image rather than per frame in flight.
 */
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#ifndef GLFW_INCLUDE_VULKAN
#define GLFW_INCLUDE_VULKAN
#endif
#include <GLFW/glfw3.h>

#if defined(DEBUG) || !defined(NDEBUG)
inline constexpr bool DEFAULT_ENABLE_VALIDATION_LAYERS = true;
#else
inline constexpr bool DEFAULT_ENABLE_VALIDATION_LAYERS = false;
#endif

/**
 * @brief Startup configuration for `VulkanApp`.
 *
 * Designed so users can customize window size, title, shaders, clear color,
 * and validation layers from `main.cpp` (or tests) without touching `VulkanApp`.
 */
struct AppConfig {
	/** Initial window width in screen coordinates (may differ from pixels on HiDPI). */
	uint32_t width = 800;

	/** Initial window height in screen coordinates. */
	uint32_t height = 600;

	/** Owning window & `VkApplicationInfo::pApplicationName` title string. */
	std::string title = "Vulkan Application";

	/** Whether the user can resize the window (triggers swap chain recreation). */
	bool resizable = true;

	/** Enables `VK_LAYER_KHRONOS_validation` + debug messenger (defaults ON in debug). */
	bool enableValidationLayers = DEFAULT_ENABLE_VALIDATION_LAYERS;

	/** Directory containing the executable (`argv[0]` parent) for shader lookup. */
	std::filesystem::path executableDir{};

	/** Compiled SPIR-V vertex shader filename (resolved via `resolveShaderPath`). */
	std::string vertexShader = "triangle.vert.spv";

	/** Compiled SPIR-V fragment shader filename (resolved via `resolveShaderPath`). */
	std::string fragmentShader = "triangle.frag.spv";

	/** Background clear color (RGBA in linear space; converted to sRGB by swapchain). */
	std::array<float, 4> clearColor = {0.012f, 0.012f, 0.024f, 1.0f};
};

/**
 * @brief Complete Vulkan application lifecycle coordinator.
 *
 * Lifecycle order (matching vulkan-tutorial.com):
 *   1. `initWindow()`  — Initialize GLFW and create the native OS window.
 *   2. `initVulkan()`  — Create instance, debug messenger, surface, devices,
 *                        swap chain, render pass, pipeline, framebuffers,
 *                        command pool/buffers, and synchronization primitives.
 *   3. `mainLoop()`    — Poll window events and submit frames until closed.
 *   4. `cleanup()`     — Wait for GPU idle and destroy every handle in reverse
 *                        creation order (also invoked safely by `~VulkanApp()`).
 */
class VulkanApp {
  public:
	/**
	 * Maximum number of frames the CPU can prepare concurrently while the GPU
	 * renders earlier frames. `2` (double-buffering) keeps CPU and GPU busy
	 * without introducing excessive input latency.
	 */
	static constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;

	/** Constructs the application with optional configuration (does not open a window yet). */
	explicit VulkanApp(AppConfig config = {});

	/** Deterministic RAII destructor: guarantees all Vulkan/GLFW resources are freed. */
	~VulkanApp();

	// Non-copyable and non-movable: Vulkan handles cannot be safely aliased.
	VulkanApp(const VulkanApp &) = delete;
	VulkanApp &operator=(const VulkanApp &) = delete;
	VulkanApp(VulkanApp &&) = delete;
	VulkanApp &operator=(VulkanApp &&) = delete;

	/**
	 * @brief Runs the full application lifecycle (`initWindow` -> `initVulkan` -> `mainLoop` ->
	 * `cleanup`).
	 *
	 * @throws std::runtime_error if GLFW, Vulkan, or shader loading fails.
	 */
	void run();

  private:
	// --- Configuration & Window (Chapter: Base code) -------------------------
	AppConfig config;
	GLFWwindow *window = nullptr;
	bool glfwInitialized = false;
	bool framebufferResized = false;

	// --- Vulkan Instance, Validation & Surface (Chapters: Setup & Surface) ---
	VkInstance instance = VK_NULL_HANDLE;
	VkDebugUtilsMessengerEXT debugMessenger = VK_NULL_HANDLE;
	bool validationLayersEnabled = false;
	VkSurfaceKHR surface = VK_NULL_HANDLE;

	// --- Physical & Logical Devices + Queues (Chapters: Devices & Queues) ----
	VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
	VkDevice device = VK_NULL_HANDLE;
	uint32_t graphicsQueueFamily = 0;
	uint32_t presentQueueFamily = 0;
	VkQueue graphicsQueue = VK_NULL_HANDLE;
	VkQueue presentQueue = VK_NULL_HANDLE;

	// --- Swap Chain & Framebuffers (Chapters: Presentation & Framebuffers) ---
	VkSwapchainKHR swapChain = VK_NULL_HANDLE;
	std::vector<VkImage> swapChainImages;
	VkFormat swapChainImageFormat = VK_FORMAT_UNDEFINED;
	VkExtent2D swapChainExtent{};
	std::vector<VkImageView> swapChainImageViews;
	std::vector<VkFramebuffer> swapChainFramebuffers;

	// --- Render Pass & Graphics Pipeline (Chapter: Graphics pipeline basics) -
	VkRenderPass renderPass = VK_NULL_HANDLE;
	VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
	VkPipeline graphicsPipeline = VK_NULL_HANDLE;

	// --- Command Pool & Buffers (Chapter: Command buffers) -------------------
	VkCommandPool commandPool = VK_NULL_HANDLE;
	std::array<VkCommandBuffer, MAX_FRAMES_IN_FLIGHT> commandBuffers{};

	// --- Synchronization (Chapter: Rendering, presentation & frames in flight)
	// Acquired per frame-in-flight (CPU knows which slot is free via inFlightFences).
	std::array<VkSemaphore, MAX_FRAMES_IN_FLIGHT> imageAvailableSemaphores{};
	// Indexed per swapchain image (not per frame-in-flight!) so vkQueuePresentKHR
	// never clashes with a subsequent vkQueueSubmit (fixes VUID-00067).
	std::vector<VkSemaphore> renderFinishedSemaphores;
	// Signaled by the GPU when a frame-in-flight completes so the CPU can reuse it.
	std::array<VkFence, MAX_FRAMES_IN_FLIGHT> inFlightFences{};
	uint32_t currentFrame = 0;

	// --- Top-level lifecycle phases ------------------------------------------
	void initWindow();
	void initVulkan();
	void mainLoop();
	void cleanup() noexcept;

	// --- Vulkan setup steps (in vulkan-tutorial.com order) -------------------
	void createInstance();
	void setupDebugMessenger();
	void createSurface();
	void pickPhysicalDevice();
	void createLogicalDevice();
	void createSwapChain();
	void createImageViews();
	void createRenderPass();
	void createGraphicsPipeline();
	void createFramebuffers();
	void createCommandPool();
	void createCommandBuffers();
	void createSyncObjects();
	void createRenderFinishedSemaphores();

	// --- Frame rendering & swap chain recreation -----------------------------
	void recordCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex);
	void drawFrame();
	void recreateSwapChain();
	void cleanupSwapChain() noexcept;

	// --- Instance / device selection helpers ---------------------------------
	[[nodiscard]] std::vector<const char *> getRequiredExtensions() const;
	[[nodiscard]] bool isDeviceSuitable(VkPhysicalDevice candidate) const;
	[[nodiscard]] int rateDeviceSuitability(VkPhysicalDevice candidate) const;

	// --- GLFW & Vulkan callbacks ---------------------------------------------
	static void framebufferResizeCallback(GLFWwindow *glfwWindow, int width, int height);
	static VKAPI_ATTR VkBool32 VKAPI_CALL
	debugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
				  VkDebugUtilsMessageTypeFlagsEXT messageType,
				  const VkDebugUtilsMessengerCallbackDataEXT *pCallbackData, void *pUserData);
};
