/**
 * @file vulkan_app.cpp
 * @brief Complete Hello Triangle Vulkan renderer following vulkan-tutorial.com conventions.
 *
 * Every function is documented with both *what* Vulkan call is being made and
 * *why* the driver requires each parameter, along with `[Next Step]` signposts
 * pointing to the exact vulkan-tutorial.com chapters for expanding this starter
 * into a full 3D renderer.
 */
#include "vulkan_app.hpp"

#include "vulkan_utils.hpp"

#include <array>
#include <cstring>
#include <format>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace {

// Standard Khronos validation layer bundled with the LunarG Vulkan SDK and MSYS2.
// Catches invalid API usage, thread races, leaked handles, and barrier bugs.
constexpr std::array<const char *, 1> VALIDATION_LAYERS = {
	"VK_LAYER_KHRONOS_validation",
};

// Required device extensions: VK_KHR_swapchain allows presenting rendered images
// to an OS window surface (compute-only Vulkan apps do not need a swap chain).
constexpr std::array<const char *, 1> DEVICE_EXTENSIONS = {
	VK_KHR_SWAPCHAIN_EXTENSION_NAME,
};

// Push constant payload sent directly in the command buffer each frame without
// allocating a descriptor set or uniform buffer (guaranteed >= 128 bytes).
struct PushConstantData {
	float time = 0.0f;
};

// Checks whether every layer listed in VALIDATION_LAYERS is installed locally.
bool checkValidationLayerSupport() {
	uint32_t layerCount = 0;
	vkEnumerateInstanceLayerProperties(&layerCount, nullptr);
	if(layerCount == 0) {
		return false;
	}

	std::vector<VkLayerProperties> availableLayers(layerCount);
	vkEnumerateInstanceLayerProperties(&layerCount, availableLayers.data());

	for(const char *layerName : VALIDATION_LAYERS) {
		bool layerFound = false;
		for(const auto &layerProperties : availableLayers) {
			if(std::strcmp(layerName, layerProperties.layerName) == 0) {
				layerFound = true;
				break;
			}
		}
		if(!layerFound) {
			return false;
		}
	}
	return true;
}

// Checks whether a physical GPU supports every extension in DEVICE_EXTENSIONS.
bool checkDeviceExtensionSupport(VkPhysicalDevice device) {
	uint32_t extensionCount = 0;
	vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, nullptr);
	if(extensionCount == 0) {
		return false;
	}

	std::vector<VkExtensionProperties> availableExtensions(extensionCount);
	vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount,
										 availableExtensions.data());

	std::set<std::string_view> requiredExtensions(DEVICE_EXTENSIONS.begin(),
												  DEVICE_EXTENSIONS.end());

	for(const auto &extension : availableExtensions) {
		requiredExtensions.erase(extension.extensionName);
	}
	return requiredExtensions.empty();
}

// Checks whether a specific instance extension is advertised by the Vulkan loader.
bool hasInstanceExtension(std::string_view extensionName) {
	uint32_t count = 0;
	vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr);
	if(count == 0) {
		return false;
	}

	std::vector<VkExtensionProperties> extensions(count);
	vkEnumerateInstanceExtensionProperties(nullptr, &count, extensions.data());

	for(const auto &ext : extensions) {
		if(std::string_view(ext.extensionName) == extensionName) {
			return true;
		}
	}
	return false;
}

// Checks whether a specific device extension is advertised by a physical GPU.
bool hasDeviceExtension(VkPhysicalDevice device, std::string_view extensionName) {
	uint32_t count = 0;
	vkEnumerateDeviceExtensionProperties(device, nullptr, &count, nullptr);
	if(count == 0) {
		return false;
	}

	std::vector<VkExtensionProperties> extensions(count);
	vkEnumerateDeviceExtensionProperties(device, nullptr, &count, extensions.data());

	for(const auto &ext : extensions) {
		if(std::string_view(ext.extensionName) == extensionName) {
			return true;
		}
	}
	return false;
}

// Small RAII guard for temporary VkShaderModule handles during pipeline creation.
// Ensures shader modules are always destroyed even if vkCreateGraphicsPipelines throws.
struct ShaderModuleGuard {
	VkDevice device = VK_NULL_HANDLE;
	VkShaderModule handle = VK_NULL_HANDLE;

	ShaderModuleGuard(VkDevice dev, VkShaderModule mod) noexcept : device(dev), handle(mod) {}

	~ShaderModuleGuard() {
		if(device != VK_NULL_HANDLE && handle != VK_NULL_HANDLE) {
			vkDestroyShaderModule(device, handle, nullptr);
		}
	}

	ShaderModuleGuard(const ShaderModuleGuard &) = delete;
	ShaderModuleGuard &operator=(const ShaderModuleGuard &) = delete;
};

} // namespace

// =============================================================================
//  Construction, Destruction & Public Entry Point
// =============================================================================

VulkanApp::VulkanApp(AppConfig appConfig) : config(std::move(appConfig)) {}

VulkanApp::~VulkanApp() {
	// RAII safety net: if initVulkan() threw halfway through, cleanup() releases
	// every handle that was already created in exact reverse order.
	cleanup();
}

void VulkanApp::run() {
	initWindow();
	initVulkan();
	mainLoop();
	cleanup();
}

// =============================================================================
//  1. Window Initialization (vulkan-tutorial.com: "Base code")
// =============================================================================

void VulkanApp::initWindow() {
	if(glfwInit() != GLFW_TRUE) {
		throw std::runtime_error("Failed to initialize GLFW");
	}
	glfwInitialized = true;

	if(glfwVulkanSupported() != GLFW_TRUE) {
		throw std::runtime_error("Vulkan is not supported by the local graphics driver or loader");
	}

	// Tell GLFW NOT to create an OpenGL context—we will manage Vulkan ourselves.
	glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
	glfwWindowHint(GLFW_RESIZABLE, config.resizable ? GLFW_TRUE : GLFW_FALSE);

	const char *windowTitle = config.title.empty() ? "Vulkan Application" : config.title.c_str();

	window = glfwCreateWindow(static_cast<int>(config.width), static_cast<int>(config.height),
							  windowTitle, nullptr, nullptr);
	if(window == nullptr) {
		throw std::runtime_error("Failed to create GLFW window");
	}

	// Store `this` inside the GLFWwindow so static callbacks can reach our instance.
	glfwSetWindowUserPointer(window, this);
	glfwSetFramebufferSizeCallback(window, framebufferResizeCallback);
}

void VulkanApp::framebufferResizeCallback(GLFWwindow *glfwWindow, int /*width*/, int /*height*/) {
	auto *app = static_cast<VulkanApp *>(glfwGetWindowUserPointer(glfwWindow));
	if(app != nullptr) {
		app->framebufferResized = true;
	}
}

// =============================================================================
//  2. Vulkan Initialization Coordinator
// =============================================================================

void VulkanApp::initVulkan() {
	createInstance();
	setupDebugMessenger();
	createSurface();
	pickPhysicalDevice();
	createLogicalDevice();
	createSwapChain();
	createImageViews();
	createRenderPass();
	createGraphicsPipeline();
	createFramebuffers();
	createCommandPool();
	createCommandBuffers();
	createSyncObjects();
}

// =============================================================================
//  3. Instance & Validation Layers (vulkan-tutorial.com: "Instance" & "Validation layers")
// =============================================================================

std::vector<const char *> VulkanApp::getRequiredExtensions() const {
	uint32_t glfwExtensionCount = 0;
	const char **glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);
	if(glfwExtensions == nullptr) {
		throw std::runtime_error("Failed to query required GLFW Vulkan extensions");
	}

	std::vector<const char *> extensions(glfwExtensions, glfwExtensions + glfwExtensionCount);

	if(validationLayersEnabled) {
		extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
	}

	return extensions;
}

VKAPI_ATTR VkBool32 VKAPI_CALL VulkanApp::debugCallback(
	VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
	VkDebugUtilsMessageTypeFlagsEXT /*messageType*/,
	const VkDebugUtilsMessengerCallbackDataEXT *pCallbackData, void * /*pUserData*/) {
	const char *severityTag = "INFO";
	if((messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0) {
		severityTag = "ERROR";
	} else if((messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) != 0) {
		severityTag = "WARN";
	}

	std::cerr << std::format("[Vulkan {}] {}\n", severityTag, pCallbackData->pMessage);

	// Returning VK_FALSE tells Vulkan NOT to abort the API call that triggered
	// the message (VK_TRUE is reserved for testing the validation layers themselves).
	return VK_FALSE;
}

void VulkanApp::createInstance() {
	validationLayersEnabled = config.enableValidationLayers;
	if(validationLayersEnabled && !checkValidationLayerSupport()) {
		std::cerr << "warning: Validation layers requested, but VK_LAYER_KHRONOS_validation "
					 "is not installed. Continuing without validation.\n";
		validationLayersEnabled = false;
	}

	const char *appName = config.title.empty() ? "Vulkan Application" : config.title.c_str();

	// Optional metadata that helps GPU drivers enable game/engine-specific optimizations.
	// Note: Upgrade apiVersion to VK_API_VERSION_1_3 when adopting dynamic rendering
	// or synchronization2.
	const VkApplicationInfo appInfo{
		.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
		.pApplicationName = appName,
		.applicationVersion = VK_MAKE_VERSION(1, 0, 0),
		.pEngineName = "No Engine",
		.engineVersion = VK_MAKE_VERSION(1, 0, 0),
		.apiVersion = VK_API_VERSION_1_0,
	};

	std::vector<const char *> extensions = getRequiredExtensions();

	VkInstanceCreateInfo createInfo{
		.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
		.pApplicationInfo = &appInfo,
	};

	// macOS / MoltenVK portability support: MoltenVK is a Vulkan portability driver
	// running on Apple Metal, so newer loaders require VK_KHR_portability_enumeration.
#ifdef VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME
	constexpr std::string_view portabilityExt = VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME;
#else
	constexpr std::string_view portabilityExt = "VK_KHR_portability_enumeration";
#endif
	if(hasInstanceExtension(portabilityExt)) {
		extensions.push_back(portabilityExt.data());
#ifdef VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR
		createInfo.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
#else
		createInfo.flags |= 0x00000001u;
#endif
	}

	createInfo.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
	createInfo.ppEnabledExtensionNames = extensions.data();

	// Chain a temporary debug messenger into createInfo.pNext so validation layers
	// also check vkCreateInstance and vkDestroyInstance before/after the persistent
	// debugMessenger exists.
	VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo{};
	if(validationLayersEnabled) {
		createInfo.enabledLayerCount = static_cast<uint32_t>(VALIDATION_LAYERS.size());
		createInfo.ppEnabledLayerNames = VALIDATION_LAYERS.data();

		populateDebugMessengerCreateInfo(debugCreateInfo, debugCallback);
		createInfo.pNext = &debugCreateInfo;
	} else {
		createInfo.enabledLayerCount = 0;
		createInfo.pNext = nullptr;
	}

	checkVkResult(vkCreateInstance(&createInfo, nullptr, &instance), "vkCreateInstance");
}

void VulkanApp::setupDebugMessenger() {
	if(!validationLayersEnabled) {
		return;
	}

	VkDebugUtilsMessengerCreateInfoEXT createInfo{};
	populateDebugMessengerCreateInfo(createInfo, debugCallback);

	checkVkResult(createDebugUtilsMessengerEXT(instance, &createInfo, nullptr, &debugMessenger),
				  "createDebugUtilsMessengerEXT");
}

// =============================================================================
//  4. Window Surface (vulkan-tutorial.com: "Window surface")
// =============================================================================

void VulkanApp::createSurface() {
	// GLFW abstracts Win32 HWND, X11/Wayland, and macOS CAMetalLayer creation.
	checkVkResult(glfwCreateWindowSurface(instance, window, nullptr, &surface),
				  "glfwCreateWindowSurface");
}

// =============================================================================
//  5. Physical Device Selection (vulkan-tutorial.com: "Physical devices")
// =============================================================================

bool VulkanApp::isDeviceSuitable(VkPhysicalDevice candidate) const {
	const QueueFamilyIndices indices = findQueueFamilies(candidate, surface);
	if(!indices.isComplete()) {
		return false;
	}

	if(!checkDeviceExtensionSupport(candidate)) {
		return false;
	}

	// Only query swap chain support AFTER verifying VK_KHR_swapchain is supported.
	const SwapChainSupportDetails swapChainSupport = querySwapChainSupport(candidate, surface);
	return swapChainSupport.isAdequate();
}

int VulkanApp::rateDeviceSuitability(VkPhysicalDevice candidate) const {
	if(!isDeviceSuitable(candidate)) {
		return 0;
	}

	VkPhysicalDeviceProperties deviceProperties{};
	vkGetPhysicalDeviceProperties(candidate, &deviceProperties);

	// [Next Step — vulkan-tutorial.com: "Texture mapping" / "Multisampling"]
	// Query VkPhysicalDeviceFeatures here if you require optional features such as
	// samplerAnisotropy or sampleRateShading.

	int score = 100;
	if(deviceProperties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
		score += 1000;
	} else if(deviceProperties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) {
		score += 500;
	}

	// Larger maximum 2D texture dimension is a useful tie-breaker between similar GPUs.
	score += static_cast<int>(deviceProperties.limits.maxImageDimension2D / 1024);
	return score;
}

void VulkanApp::pickPhysicalDevice() {
	uint32_t deviceCount = 0;
	vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);
	if(deviceCount == 0) {
		throw std::runtime_error("Failed to find GPUs with Vulkan support");
	}

	std::vector<VkPhysicalDevice> devices(deviceCount);
	vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data());

	VkPhysicalDevice bestDevice = VK_NULL_HANDLE;
	int bestScore = 0;

	for(const auto &candidate : devices) {
		const int score = rateDeviceSuitability(candidate);
		if(score > bestScore) {
			bestDevice = candidate;
			bestScore = score;
		}
	}

	if(bestDevice == VK_NULL_HANDLE) {
		throw std::runtime_error("Failed to find a suitable GPU for Vulkan rendering");
	}

	physicalDevice = bestDevice;
	const QueueFamilyIndices indices = findQueueFamilies(physicalDevice, surface);
	graphicsQueueFamily = indices.graphicsFamily.value();
	presentQueueFamily = indices.presentFamily.value();

	VkPhysicalDeviceProperties props{};
	vkGetPhysicalDeviceProperties(physicalDevice, &props);
	std::cout << std::format("Selected Vulkan GPU: {} (Vulkan {}.{}.{})\n", props.deviceName,
							 VK_API_VERSION_MAJOR(props.apiVersion),
							 VK_API_VERSION_MINOR(props.apiVersion),
							 VK_API_VERSION_PATCH(props.apiVersion));
}

// =============================================================================
//  6. Logical Device & Queues (vulkan-tutorial.com: "Logical device and queues")
// =============================================================================

void VulkanApp::createLogicalDevice() {
	// Deduplicate queue family indices via std::set: Vulkan rejects duplicate
	// VkDeviceQueueCreateInfo entries referencing the same queueFamilyIndex.
	const std::set<uint32_t> uniqueQueueFamilies = {
		graphicsQueueFamily,
		presentQueueFamily,
	};

	const float queuePriority = 1.0f;
	std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
	queueCreateInfos.reserve(uniqueQueueFamilies.size());

	for(const uint32_t queueFamily : uniqueQueueFamilies) {
		queueCreateInfos.push_back({
			.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
			.queueFamilyIndex = queueFamily,
			.queueCount = 1,
			.pQueuePriorities = &queuePriority,
		});
	}

	// [Next Step — vulkan-tutorial.com: "Texture mapping" / "Multisampling"]
	// Enable requested features here, e.g. deviceFeatures.samplerAnisotropy = VK_TRUE;
	const VkPhysicalDeviceFeatures deviceFeatures{};

	std::vector<const char *> enabledExtensions(DEVICE_EXTENSIONS.begin(), DEVICE_EXTENSIONS.end());

	// Per the Vulkan spec, if a device advertises VK_KHR_portability_subset (e.g.
	// MoltenVK on macOS), it MUST be included in ppEnabledExtensionNames.
	if(hasDeviceExtension(physicalDevice, "VK_KHR_portability_subset")) {
		enabledExtensions.push_back("VK_KHR_portability_subset");
	}

	VkDeviceCreateInfo createInfo{
		.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
		.queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size()),
		.pQueueCreateInfos = queueCreateInfos.data(),
		.enabledExtensionCount = static_cast<uint32_t>(enabledExtensions.size()),
		.ppEnabledExtensionNames = enabledExtensions.data(),
		.pEnabledFeatures = &deviceFeatures,
	};

	// Use runtime `validationLayersEnabled` (not a compile-time constant) so we
	// never try to enable missing layers if fallback disabled them in createInstance().
	if(validationLayersEnabled) {
		createInfo.enabledLayerCount = static_cast<uint32_t>(VALIDATION_LAYERS.size());
		createInfo.ppEnabledLayerNames = VALIDATION_LAYERS.data();
	} else {
		createInfo.enabledLayerCount = 0;
	}

	checkVkResult(vkCreateDevice(physicalDevice, &createInfo, nullptr, &device), "vkCreateDevice");

	vkGetDeviceQueue(device, graphicsQueueFamily, 0, &graphicsQueue);
	vkGetDeviceQueue(device, presentQueueFamily, 0, &presentQueue);
}

// =============================================================================
//  7. Swap Chain & Image Views (vulkan-tutorial.com: "Presentation")
// =============================================================================

void VulkanApp::createSwapChain() {
	const SwapChainSupportDetails swapChainSupport = querySwapChainSupport(physicalDevice, surface);

	const VkSurfaceFormatKHR surfaceFormat = chooseSwapSurfaceFormat(swapChainSupport.formats);
	const VkPresentModeKHR presentMode = chooseSwapPresentMode(swapChainSupport.presentModes);

	int fbWidth = 0;
	int fbHeight = 0;
	glfwGetFramebufferSize(window, &fbWidth, &fbHeight);
	const VkExtent2D extent =
		chooseSwapExtent(swapChainSupport.capabilities, static_cast<uint32_t>(fbWidth),
						 static_cast<uint32_t>(fbHeight));

	// Request one more than minImageCount so we don't stall waiting on the driver
	// before we can acquire another image to render into.
	uint32_t imageCount = swapChainSupport.capabilities.minImageCount + 1;
	if(swapChainSupport.capabilities.maxImageCount > 0 &&
	   imageCount > swapChainSupport.capabilities.maxImageCount) {
		imageCount = swapChainSupport.capabilities.maxImageCount;
	}

	VkSwapchainCreateInfoKHR createInfo{
		.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
		.surface = surface,
		.minImageCount = imageCount,
		.imageFormat = surfaceFormat.format,
		.imageColorSpace = surfaceFormat.colorSpace,
		.imageExtent = extent,
		.imageArrayLayers = 1,
		.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
		.preTransform = swapChainSupport.capabilities.currentTransform,
		.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
		.presentMode = presentMode,
		.clipped = VK_TRUE,
		.oldSwapchain = VK_NULL_HANDLE,
	};

	const std::array<uint32_t, 2> queueFamilyIndices = {
		graphicsQueueFamily,
		presentQueueFamily,
	};

	if(graphicsQueueFamily != presentQueueFamily) {
		// Concurrent mode avoids explicit queue-ownership barriers when graphics and
		// present belong to different hardware families.
		createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
		createInfo.queueFamilyIndexCount = static_cast<uint32_t>(queueFamilyIndices.size());
		createInfo.pQueueFamilyIndices = queueFamilyIndices.data();
	} else {
		// Exclusive mode offers best performance when one family handles both roles.
		createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
	}

	checkVkResult(vkCreateSwapchainKHR(device, &createInfo, nullptr, &swapChain),
				  "vkCreateSwapchainKHR");

	uint32_t actualImageCount = 0;
	vkGetSwapchainImagesKHR(device, swapChain, &actualImageCount, nullptr);
	swapChainImages.resize(actualImageCount);
	vkGetSwapchainImagesKHR(device, swapChain, &actualImageCount, swapChainImages.data());

	swapChainImageFormat = surfaceFormat.format;
	swapChainExtent = extent;
}

void VulkanApp::createImageViews() {
	swapChainImageViews.resize(swapChainImages.size(), VK_NULL_HANDLE);

	// A VkImageView describes how to access a VkImage (which aspect, mip levels,
	// array layers, and channel swizzle).
	for(size_t i = 0; i < swapChainImages.size(); ++i) {
		const VkImageViewCreateInfo createInfo{
			.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
			.image = swapChainImages[i],
			.viewType = VK_IMAGE_VIEW_TYPE_2D,
			.format = swapChainImageFormat,
			.components =
				{
					.r = VK_COMPONENT_SWIZZLE_IDENTITY,
					.g = VK_COMPONENT_SWIZZLE_IDENTITY,
					.b = VK_COMPONENT_SWIZZLE_IDENTITY,
					.a = VK_COMPONENT_SWIZZLE_IDENTITY,
				},
			.subresourceRange =
				{
					.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
					.baseMipLevel = 0,
					.levelCount = 1,
					.baseArrayLayer = 0,
					.layerCount = 1,
				},
		};

		checkVkResult(vkCreateImageView(device, &createInfo, nullptr, &swapChainImageViews[i]),
					  "vkCreateImageView");
	}
}

// =============================================================================
//  8. Render Pass & Graphics Pipeline (vulkan-tutorial.com: "Graphics pipeline")
// =============================================================================

void VulkanApp::createRenderPass() {
	// Describes the single color attachment rendered to and presented on screen.
	const VkAttachmentDescription colorAttachment{
		.format = swapChainImageFormat,
		.samples = VK_SAMPLE_COUNT_1_BIT,
		.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,	 // Clear framebuffer at pass start
		.storeOp = VK_ATTACHMENT_STORE_OP_STORE, // Keep pixels for presentation
		.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
		.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
		.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,		// Previous contents ignored
		.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, // Ready for vkQueuePresentKHR
	};

	// Matches `layout(location = 0) out vec4 outColor` in triangle.frag.
	const VkAttachmentReference colorAttachmentRef{
		.attachment = 0,
		.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
	};

	const VkSubpassDescription subpass{
		.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
		.colorAttachmentCount = 1,
		.pColorAttachments = &colorAttachmentRef,
	};

	// [Next Step — vulkan-tutorial.com: "Depth buffering" / "Multisampling"]
	// Add a depth attachment (VK_ATTACHMENT_LOAD_OP_CLEAR,
	// VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) and include
	// VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT in this dependency.
	//
	// Ensure the render pass waits until the swapchain image is actually acquired
	// (COLOR_ATTACHMENT_OUTPUT_BIT) before transitioning its layout from UNDEFINED.
	const VkSubpassDependency dependency{
		.srcSubpass = VK_SUBPASS_EXTERNAL,
		.dstSubpass = 0,
		.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
		.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
		.srcAccessMask = 0,
		.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
	};

	const VkRenderPassCreateInfo renderPassInfo{
		.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
		.attachmentCount = 1,
		.pAttachments = &colorAttachment,
		.subpassCount = 1,
		.pSubpasses = &subpass,
		.dependencyCount = 1,
		.pDependencies = &dependency,
	};

	checkVkResult(vkCreateRenderPass(device, &renderPassInfo, nullptr, &renderPass),
				  "vkCreateRenderPass");
}

void VulkanApp::createGraphicsPipeline() {
	// Resolve and load compiled SPIR-V shaders from disk.
	const std::filesystem::path vertPath =
		resolveShaderPath(config.vertexShader, config.executableDir);
	const std::filesystem::path fragPath =
		resolveShaderPath(config.fragmentShader, config.executableDir);

	const std::vector<uint32_t> vertSpirv = readSpirvFile(vertPath);
	const std::vector<uint32_t> fragSpirv = readSpirvFile(fragPath);

	// RAII guards ensure modules are destroyed on both normal exit and exceptions.
	const ShaderModuleGuard vertModule{device, createShaderModule(device, vertSpirv)};
	const ShaderModuleGuard fragModule{device, createShaderModule(device, fragSpirv)};

	const std::array<VkPipelineShaderStageCreateInfo, 2> shaderStages = {{
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
			.stage = VK_SHADER_STAGE_VERTEX_BIT,
			.module = vertModule.handle,
			.pName = "main",
		},
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
			.stage = VK_SHADER_STAGE_FRAGMENT_BIT,
			.module = fragModule.handle,
			.pName = "main",
		},
	}};

	// Dynamic viewport & scissor avoid rebuilding the entire pipeline on window resize.
	constexpr std::array<VkDynamicState, 2> dynamicStates = {
		VK_DYNAMIC_STATE_VIEWPORT,
		VK_DYNAMIC_STATE_SCISSOR,
	};
	const VkPipelineDynamicStateCreateInfo dynamicState{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
		.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()),
		.pDynamicStates = dynamicStates.data(),
	};

	// [Next Step — vulkan-tutorial.com: "Vertex buffers -> Vertex input description"]
	// For our bufferless Hello Triangle, vertices live inside triangle.vert. Once
	// you add a Vertex struct, populate pVertexBindingDescriptions and
	// pVertexAttributeDescriptions here.
	const VkPipelineVertexInputStateCreateInfo vertexInputInfo{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
	};

	const VkPipelineInputAssemblyStateCreateInfo inputAssembly{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
		.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
		.primitiveRestartEnable = VK_FALSE,
	};

	const VkPipelineViewportStateCreateInfo viewportState{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
		.viewportCount = 1,
		.scissorCount = 1,
	};

	// Note: If you add 3D perspective projection using GLM with `proj[1][1] *= -1`,
	// switch frontFace to VK_FRONT_FACE_COUNTER_CLOCKWISE and enable
	// VK_CULL_MODE_BACK_BIT.
	const VkPipelineRasterizationStateCreateInfo rasterizer{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
		.depthClampEnable = VK_FALSE,
		.rasterizerDiscardEnable = VK_FALSE,
		.polygonMode = VK_POLYGON_MODE_FILL,
		.cullMode = VK_CULL_MODE_NONE,
		.frontFace = VK_FRONT_FACE_CLOCKWISE,
		.depthBiasEnable = VK_FALSE,
		.lineWidth = 1.0f,
	};

	const VkPipelineMultisampleStateCreateInfo multisampling{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
		.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
		.sampleShadingEnable = VK_FALSE,
	};

	const VkPipelineColorBlendAttachmentState colorBlendAttachment{
		.blendEnable = VK_FALSE,
		.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
						  VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
	};

	const VkPipelineColorBlendStateCreateInfo colorBlending{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
		.logicOpEnable = VK_FALSE,
		.attachmentCount = 1,
		.pAttachments = &colorBlendAttachment,
	};

	// Push constants let us stream a small struct (here `PushConstantData::time`)
	// directly to the fragment shader every frame.
	// [Next Step — vulkan-tutorial.com: "Uniform buffers"]
	// Add VkDescriptorSetLayout handles to pSetLayouts here for UBOs & textures.
	const VkPushConstantRange pushConstantRange{
		.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
		.offset = 0,
		.size = sizeof(PushConstantData),
	};

	const VkPipelineLayoutCreateInfo pipelineLayoutInfo{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
		.setLayoutCount = 0,
		.pSetLayouts = nullptr,
		.pushConstantRangeCount = 1,
		.pPushConstantRanges = &pushConstantRange,
	};

	checkVkResult(vkCreatePipelineLayout(device, &pipelineLayoutInfo, nullptr, &pipelineLayout),
				  "vkCreatePipelineLayout");

	const VkGraphicsPipelineCreateInfo pipelineInfo{
		.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
		.stageCount = static_cast<uint32_t>(shaderStages.size()),
		.pStages = shaderStages.data(),
		.pVertexInputState = &vertexInputInfo,
		.pInputAssemblyState = &inputAssembly,
		.pViewportState = &viewportState,
		.pRasterizationState = &rasterizer,
		.pMultisampleState = &multisampling,
		.pDepthStencilState = nullptr, // [Next Step] Attach depth testing here
		.pColorBlendState = &colorBlending,
		.pDynamicState = &dynamicState,
		.layout = pipelineLayout,
		.renderPass = renderPass,
		.subpass = 0,
	};

	checkVkResult(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr,
											&graphicsPipeline),
				  "vkCreateGraphicsPipelines");
}

// =============================================================================
//  9. Framebuffers, Command Pool & Command Buffers (vulkan-tutorial.com: "Drawing")
// =============================================================================

void VulkanApp::createFramebuffers() {
	swapChainFramebuffers.resize(swapChainImageViews.size(), VK_NULL_HANDLE);

	for(size_t i = 0; i < swapChainImageViews.size(); ++i) {
		const std::array<VkImageView, 1> attachments = {swapChainImageViews[i]};

		const VkFramebufferCreateInfo framebufferInfo{
			.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
			.renderPass = renderPass,
			.attachmentCount = static_cast<uint32_t>(attachments.size()),
			.pAttachments = attachments.data(),
			.width = swapChainExtent.width,
			.height = swapChainExtent.height,
			.layers = 1,
		};

		checkVkResult(
			vkCreateFramebuffer(device, &framebufferInfo, nullptr, &swapChainFramebuffers[i]),
			"vkCreateFramebuffer");
	}
}

void VulkanApp::createCommandPool() {
	// VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT lets us re-record individual
	// command buffers every frame instead of resetting the entire pool at once.
	const VkCommandPoolCreateInfo poolInfo{
		.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
		.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
		.queueFamilyIndex = graphicsQueueFamily,
	};

	checkVkResult(vkCreateCommandPool(device, &poolInfo, nullptr, &commandPool),
				  "vkCreateCommandPool");
}

void VulkanApp::createCommandBuffers() {
	const VkCommandBufferAllocateInfo allocInfo{
		.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
		.commandPool = commandPool,
		.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
		.commandBufferCount = MAX_FRAMES_IN_FLIGHT,
	};

	checkVkResult(vkAllocateCommandBuffers(device, &allocInfo, commandBuffers.data()),
				  "vkAllocateCommandBuffers");
}

void VulkanApp::recordCommandBuffer(VkCommandBuffer commandBuffer, uint32_t imageIndex) {
	const VkCommandBufferBeginInfo beginInfo{
		.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
	};
	checkVkResult(vkBeginCommandBuffer(commandBuffer, &beginInfo), "vkBeginCommandBuffer");

	VkClearValue clearValue{};
	clearValue.color = {{
		config.clearColor[0],
		config.clearColor[1],
		config.clearColor[2],
		config.clearColor[3],
	}};

	const VkRenderPassBeginInfo renderPassInfo{
		.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
		.renderPass = renderPass,
		.framebuffer = swapChainFramebuffers[imageIndex],
		.renderArea =
			{
				.offset = {0, 0},
				.extent = swapChainExtent,
			},
		.clearValueCount = 1,
		.pClearValues = &clearValue,
	};

	vkCmdBeginRenderPass(commandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
	vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, graphicsPipeline);

	// Supply dynamic viewport & scissor declared in createGraphicsPipeline().
	const VkViewport viewport{
		.x = 0.0f,
		.y = 0.0f,
		.width = static_cast<float>(swapChainExtent.width),
		.height = static_cast<float>(swapChainExtent.height),
		.minDepth = 0.0f,
		.maxDepth = 1.0f,
	};
	vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

	const VkRect2D scissor{
		.offset = {0, 0},
		.extent = swapChainExtent,
	};
	vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

	// Stream elapsed time (seconds) to triangle.frag for smooth RGB animation.
	const PushConstantData pushConstants{
		.time = static_cast<float>(glfwGetTime()),
	};
	vkCmdPushConstants(commandBuffer, pipelineLayout, VK_SHADER_STAGE_FRAGMENT_BIT, 0,
					   sizeof(PushConstantData), &pushConstants);

	// [Next Step — vulkan-tutorial.com: "Vertex buffers" / "Index buffer"]
	// Bind vertex/index buffers + descriptor sets here, then replace vkCmdDraw
	// with vkCmdDrawIndexed.
	vkCmdDraw(commandBuffer, 3, 1, 0, 0);

	vkCmdEndRenderPass(commandBuffer);
	checkVkResult(vkEndCommandBuffer(commandBuffer), "vkEndCommandBuffer");
}

// =============================================================================
//  10. Synchronization Primitives (Semaphores & Fences)
// =============================================================================

void VulkanApp::createRenderFinishedSemaphores() {
	// IMPORTANT (VUID-vkQueueSubmit-pSignalSemaphores-00067):
	// `renderFinishedSemaphores` MUST be sized to `swapChainImages.size()` and
	// indexed by `imageIndex`, NOT by `currentFrame`!
	//
	// Why? vkQueuePresentKHR waits on `renderFinishedSemaphores[imageIndex]` while
	// presenting an image, and the presentation engine does not release that
	// semaphore until that specific swapchain image is re-acquired later.
	// Indexing by `currentFrame` can reuse a semaphore still held by the swapchain!
	renderFinishedSemaphores.resize(swapChainImages.size(), VK_NULL_HANDLE);

	const VkSemaphoreCreateInfo semaphoreInfo{
		.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
	};

	for(auto &semaphore : renderFinishedSemaphores) {
		checkVkResult(vkCreateSemaphore(device, &semaphoreInfo, nullptr, &semaphore),
					  "vkCreateSemaphore (renderFinished)");
	}
}

void VulkanApp::createSyncObjects() {
	const VkSemaphoreCreateInfo semaphoreInfo{
		.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
	};

	// Start fences SIGNALED so the very first vkWaitForFences() in drawFrame()
	// returns immediately instead of deadlocking forever.
	const VkFenceCreateInfo fenceInfo{
		.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
		.flags = VK_FENCE_CREATE_SIGNALED_BIT,
	};

	for(size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
		checkVkResult(
			vkCreateSemaphore(device, &semaphoreInfo, nullptr, &imageAvailableSemaphores[i]),
			"vkCreateSemaphore (imageAvailable)");
		checkVkResult(vkCreateFence(device, &fenceInfo, nullptr, &inFlightFences[i]),
					  "vkCreateFence");
	}

	createRenderFinishedSemaphores();
}

// =============================================================================
//  11. Main Loop, Frame Rendering & Swap Chain Recreation
// =============================================================================

void VulkanApp::mainLoop() {
	while(glfwWindowShouldClose(window) == 0) {
		glfwPollEvents();
		if(glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
			glfwSetWindowShouldClose(window, GLFW_TRUE);
		}
		drawFrame();
	}

	// Wait until all asynchronous GPU work completes before destroying resources.
	if(device != VK_NULL_HANDLE) {
		vkDeviceWaitIdle(device);
	}
}

void VulkanApp::drawFrame() {
	// 1. Wait on the CPU until the GPU finishes the previous frame using this slot.
	checkVkResult(vkWaitForFences(device, 1, &inFlightFences[currentFrame], VK_TRUE, UINT64_MAX),
				  "vkWaitForFences");

	// 2. Acquire the next presentable image from the swap chain.
	uint32_t imageIndex = 0;
	VkResult result =
		vkAcquireNextImageKHR(device, swapChain, UINT64_MAX, imageAvailableSemaphores[currentFrame],
							  VK_NULL_HANDLE, &imageIndex);

	if(result == VK_ERROR_OUT_OF_DATE_KHR) {
		// Recreate BEFORE resetting inFlightFences[currentFrame] so returning early
		// cannot leave the fence unsignaled (which would deadlock the next frame).
		recreateSwapChain();
		return;
	}
	if(result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
		checkVkResult(result, "vkAcquireNextImageKHR");
	}

	// 3. Only reset the fence once we know we are actually submitting work.
	checkVkResult(vkResetFences(device, 1, &inFlightFences[currentFrame]), "vkResetFences");

	// 4. Record rendering commands for this frame.
	checkVkResult(vkResetCommandBuffer(commandBuffers[currentFrame], 0), "vkResetCommandBuffer");
	recordCommandBuffer(commandBuffers[currentFrame], imageIndex);

	// 5. Submit command buffer to the graphics queue:
	//    - Wait on `imageAvailableSemaphores[currentFrame]` at COLOR_ATTACHMENT_OUTPUT.
	//    - Signal `renderFinishedSemaphores[imageIndex]` when rendering finishes.
	//    - Signal `inFlightFences[currentFrame]` so CPU knows slot is reusable.
	const std::array<VkSemaphore, 1> waitSemaphores = {imageAvailableSemaphores[currentFrame]};
	const std::array<VkPipelineStageFlags, 1> waitStages = {
		VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
	};
	const std::array<VkSemaphore, 1> signalSemaphores = {renderFinishedSemaphores[imageIndex]};

	const VkSubmitInfo submitInfo{
		.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
		.waitSemaphoreCount = static_cast<uint32_t>(waitSemaphores.size()),
		.pWaitSemaphores = waitSemaphores.data(),
		.pWaitDstStageMask = waitStages.data(),
		.commandBufferCount = 1,
		.pCommandBuffers = &commandBuffers[currentFrame],
		.signalSemaphoreCount = static_cast<uint32_t>(signalSemaphores.size()),
		.pSignalSemaphores = signalSemaphores.data(),
	};

	checkVkResult(vkQueueSubmit(graphicsQueue, 1, &submitInfo, inFlightFences[currentFrame]),
				  "vkQueueSubmit");

	// 6. Present the finished swapchain image to the window surface.
	const std::array<VkSwapchainKHR, 1> swapChains = {swapChain};
	const VkPresentInfoKHR presentInfo{
		.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
		.waitSemaphoreCount = static_cast<uint32_t>(signalSemaphores.size()),
		.pWaitSemaphores = signalSemaphores.data(),
		.swapchainCount = static_cast<uint32_t>(swapChains.size()),
		.pSwapchains = swapChains.data(),
		.pImageIndices = &imageIndex,
	};

	result = vkQueuePresentKHR(presentQueue, &presentInfo);
	if(result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || framebufferResized) {
		framebufferResized = false;
		recreateSwapChain();
	} else if(result != VK_SUCCESS) {
		checkVkResult(result, "vkQueuePresentKHR");
	}

	currentFrame = (currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
}

void VulkanApp::recreateSwapChain() {
	// When the window is minimized, framebuffer size becomes 0x0. Pause until
	// the user restores it rather than creating an invalid zero-sized swapchain.
	int width = 0;
	int height = 0;
	glfwGetFramebufferSize(window, &width, &height);
	while(width == 0 || height == 0) {
		glfwGetFramebufferSize(window, &width, &height);
		glfwWaitEvents();
		if(glfwWindowShouldClose(window) != 0) {
			return;
		}
	}

	vkDeviceWaitIdle(device);

	cleanupSwapChain();

	createSwapChain();
	createImageViews();
	createFramebuffers();
	createRenderFinishedSemaphores();
}

// =============================================================================
//  12. Deterministic Reverse-Order Cleanup
// =============================================================================

void VulkanApp::cleanupSwapChain() noexcept {
	for(VkFramebuffer framebuffer : swapChainFramebuffers) {
		if(framebuffer != VK_NULL_HANDLE) {
			vkDestroyFramebuffer(device, framebuffer, nullptr);
		}
	}
	swapChainFramebuffers.clear();

	for(VkSemaphore semaphore : renderFinishedSemaphores) {
		if(semaphore != VK_NULL_HANDLE) {
			vkDestroySemaphore(device, semaphore, nullptr);
		}
	}
	renderFinishedSemaphores.clear();

	for(VkImageView imageView : swapChainImageViews) {
		if(imageView != VK_NULL_HANDLE) {
			vkDestroyImageView(device, imageView, nullptr);
		}
	}
	swapChainImageViews.clear();

	if(swapChain != VK_NULL_HANDLE) {
		vkDestroySwapchainKHR(device, swapChain, nullptr);
		swapChain = VK_NULL_HANDLE;
	}
}

void VulkanApp::cleanup() noexcept {
	if(device != VK_NULL_HANDLE) {
		vkDeviceWaitIdle(device);

		cleanupSwapChain();

		for(VkSemaphore semaphore : imageAvailableSemaphores) {
			if(semaphore != VK_NULL_HANDLE) {
				vkDestroySemaphore(device, semaphore, nullptr);
			}
		}
		imageAvailableSemaphores.fill(VK_NULL_HANDLE);

		for(VkFence fence : inFlightFences) {
			if(fence != VK_NULL_HANDLE) {
				vkDestroyFence(device, fence, nullptr);
			}
		}
		inFlightFences.fill(VK_NULL_HANDLE);

		if(commandPool != VK_NULL_HANDLE) {
			vkDestroyCommandPool(device, commandPool, nullptr);
			commandPool = VK_NULL_HANDLE;
		}

		if(graphicsPipeline != VK_NULL_HANDLE) {
			vkDestroyPipeline(device, graphicsPipeline, nullptr);
			graphicsPipeline = VK_NULL_HANDLE;
		}

		if(pipelineLayout != VK_NULL_HANDLE) {
			vkDestroyPipelineLayout(device, pipelineLayout, nullptr);
			pipelineLayout = VK_NULL_HANDLE;
		}

		if(renderPass != VK_NULL_HANDLE) {
			vkDestroyRenderPass(device, renderPass, nullptr);
			renderPass = VK_NULL_HANDLE;
		}

		vkDestroyDevice(device, nullptr);
		device = VK_NULL_HANDLE;
	}

	if(debugMessenger != VK_NULL_HANDLE) {
		destroyDebugUtilsMessengerEXT(instance, debugMessenger, nullptr);
		debugMessenger = VK_NULL_HANDLE;
	}

	if(surface != VK_NULL_HANDLE) {
		vkDestroySurfaceKHR(instance, surface, nullptr);
		surface = VK_NULL_HANDLE;
	}

	if(instance != VK_NULL_HANDLE) {
		vkDestroyInstance(instance, nullptr);
		instance = VK_NULL_HANDLE;
	}

	if(window != nullptr) {
		glfwDestroyWindow(window);
		window = nullptr;
	}

	if(glfwInitialized) {
		glfwTerminate();
		glfwInitialized = false;
	}
}
