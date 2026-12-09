# Vulkan Learning & Extension Guide (`vulkan-tutorial.com` Companion)

This guide maps **every chapter and page of [vulkan-tutorial.com](https://vulkan-tutorial.com/)** directly onto this **Pragmatic C++23** template, explaining both what is already implemented in the starter triangle and exactly how to extend it step-by-step into a full 3D renderer.

---

## Table of Contents

1. [API Concepts & Coding Conventions](#1-api-concepts--coding-conventions)
2. [How This Template Implements `vulkan-tutorial.com`](#2-how-this-template-implements-vulkan-tutorialcom)
3. [Lifecycle & Synchronization Architecture](#3-lifecycle--synchronization-architecture)
4. [Chapter-by-Chapter Deep Dive (Implemented Baseline)](#4-chapter-by-chapter-deep-dive-implemented-baseline)
   - [Setup: Base Code, Instance & Validation Layers](#41-setup-base-code-instance--validation-layers)
   - [Setup: Physical Devices, Queue Families & Logical Device](#42-setup-physical-devices-queue-families--logical-device)
   - [Presentation: Window Surface, Swap Chain & Image Views](#43-presentation-window-surface-swap-chain--image-views)
   - [Graphics Pipeline Basics & Render Passes](#44-graphics-pipeline-basics--render-passes)
   - [Drawing: Framebuffers, Command Buffers, Sync & Swap Chain Recreation](#45-drawing-framebuffers-command-buffers-sync--swap-chain-recreation)
5. [Extending the Template (Remaining Chapters)](#5-extending-the-template-remaining-chapters)
   - [Chapter 3: Vertex, Staging & Index Buffers](#51-chapter-3-vertex-staging--index-buffers)
   - [Chapter 4: Uniform Buffers, Descriptors & GLM](#52-chapter-4-uniform-buffers-descriptors--glm)
   - [Chapter 5: Texture Mapping (`stb_image.h`)](#53-chapter-5-texture-mapping-stb_imageh)
   - [Chapter 6: Depth Buffering](#54-chapter-6-depth-buffering)
   - [Chapter 7: Loading 3D Models & Generating Mipmaps](#55-chapter-7-loading-3d-models--generating-mipmaps)
   - [Chapter 8: Multisampling (MSAA) & Compute Shaders](#56-chapter-8-multisampling-msaa--compute-shaders)
6. [Modern Vulkan 1.3 / 1.4 Roadmap](#6-modern-vulkan-13--14-roadmap)

---

## 1. API Concepts & Coding Conventions

Vulkan is an explicit, low-overhead graphics and compute API. Almost everything that OpenGL does implicitly behind the scenes (memory allocation, synchronization barriers, pipeline state compilation, render pass transitions) is declared explicitly up front in Vulkan so the driver can validate once and execute with minimal CPU cost.

### Vulkan C API Naming Rules

| Element | Prefix | Examples |
|---|---|---|
| **Functions** | `vk` (lowerCamelCase) | `vkCreateInstance`, `vkAllocateCommandBuffers`, `vkCmdDraw` |
| **Types & Handles** | `Vk` (PascalCase) | `VkInstance`, `VkDevice`, `VkSwapchainKHR`, `VkGraphicsPipelineCreateInfo` |
| **Enum Values & Macros** | `VK_` (UPPER_SNAKE_CASE) | `VK_SUCCESS`, `VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO` |
| **Extension Suffixes** | `KHR` / `EXT` | `KHR` = Khronos cross-vendor (`VK_KHR_swapchain`), `EXT` = multi-vendor (`VK_EXT_debug_utils`) |

### Key Vulkan Idioms

1. **`sType` and `pNext`**: Almost every `*CreateInfo` / `*BeginInfo` struct starts with:
   - `sType`: An explicit enum tag (e.g., `VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO`) so the driver knows the exact struct version.
   - `pNext`: Optional pointer to an extension struct chain (defaults to `nullptr` with C++20/23 designated initializers).
2. **`pAllocator`**: Most `vkCreate*` / `vkDestroy*` calls take a `const VkAllocationCallbacks *` parameter for custom CPU host allocators. Passing `nullptr` uses the driver's default allocator.
3. **Pragmatic C++23 Choices in This Template**:
   - **Standard `<vulkan/vulkan.h>` over `<vulkan/vulkan.hpp>`**: Keeps compile times fast and matches every `vulkan-tutorial.com` snippet directly.
   - **Designated Initializers**: `{ .sType = ..., .width = 800 }` automatically zero-initializes every omitted field (like `pNext` and `flags`), eliminating uninitialized-struct bugs.
   - **Exceptions + Deterministic RAII**: Like `vulkan-tutorial.com`, fatal setup errors throw `std::runtime_error` (with automatic `std::source_location` file/line context via `checkVkResult()`). Unlike raw manual cleanup, `~VulkanApp()` always calls `cleanup()` so partial initialization failures never leak handles.
   - **Project Naming**: `PascalCase` types (`VulkanApp`, `AppConfig`, `QueueFamilyIndices`, `SwapChainSupportDetails`), `camelCase` methods/variables (`createSwapChain`, `drawFrame`), `UPPER_SNAKE_CASE` constants (`MAX_FRAMES_IN_FLIGHT`).

---

## 2. How This Template Implements `vulkan-tutorial.com`

| Tutorial Section | Where It Lives in This Template | Key Symbols |
|---|---|---|
| Base code & GLFW window | [`include/vulkan_app.hpp`](../include/vulkan_app.hpp), [`src/vulkan_app.cpp`](../src/vulkan_app.cpp), [`src/main.cpp`](../src/main.cpp) | `AppConfig`, `VulkanApp::run()`, `initWindow()` |
| Instance & Validation layers | [`src/vulkan_app.cpp`](../src/vulkan_app.cpp), [`src/vulkan_utils.cpp`](../src/vulkan_utils.cpp) | `createInstance()`, `setupDebugMessenger()`, `populateDebugMessengerCreateInfo()` |
| Physical & Logical devices | [`src/vulkan_app.cpp`](../src/vulkan_app.cpp), [`include/vulkan_utils.hpp`](../include/vulkan_utils.hpp) | `QueueFamilyIndices`, `findQueueFamilies()`, `pickPhysicalDevice()`, `createLogicalDevice()` |
| Window surface & Swap chain | [`src/vulkan_app.cpp`](../src/vulkan_app.cpp), [`src/vulkan_utils.cpp`](../src/vulkan_utils.cpp) | `SwapChainSupportDetails`, `chooseSwapSurfaceFormat()`, `chooseSwapPresentMode()`, `chooseSwapExtent()`, `createSwapChain()`, `createImageViews()` |
| Shader modules & Pipeline | [`shaders/triangle.vert`](../shaders/triangle.vert), [`shaders/triangle.frag`](../shaders/triangle.frag), [`src/vulkan_utils.cpp`](../src/vulkan_utils.cpp) | `resolveShaderPath()`, `readSpirvFile()`, `createShaderModule()`, `createRenderPass()`, `createGraphicsPipeline()` |
| Framebuffers & Command buffers | [`src/vulkan_app.cpp`](../src/vulkan_app.cpp) | `createFramebuffers()`, `createCommandPool()`, `createCommandBuffers()`, `recordCommandBuffer()` |
| Sync & Swap chain recreation | [`src/vulkan_app.cpp`](../src/vulkan_app.cpp) | `createSyncObjects()`, `createRenderFinishedSemaphores()`, `drawFrame()`, `recreateSwapChain()` |

---

## 3. Lifecycle & Synchronization Architecture

### Initialization & Reverse-Order Teardown

Vulkan requires destroying child objects before their parents (e.g., `VkImageView` before `VkDevice`, `VkSurfaceKHR` before `VkInstance`). `VulkanApp::cleanup()` strictly mirrors `initVulkan()` in reverse:

```mermaid
flowchart LR
    subgraph Init["1. Setup & Pipeline Creation (initWindow + initVulkan)"]
        A1["glfwInit & Window"] --> A2["VkInstance + Debug Messenger"]
        A2 --> A3["VkSurfaceKHR"]
        A3 --> A4["Pick VkPhysicalDevice"]
        A4 --> A5["VkDevice + Queues"]
        A5 --> A6["VkSwapchainKHR + VkImageViews"]
        A6 --> A7["VkRenderPass + VkPipeline"]
        A7 --> A8["VkFramebuffers"]
        A8 --> A9["VkCommandPool + Buffers"]
        A9 --> A10["Semaphores + Fences"]
    end

    subgraph Cleanup["2. Reverse-Order Cleanup (cleanup / ~VulkanApp)"]
        C1["vkDeviceWaitIdle"] --> C2["Destroy Sync Objects"]
        C2 --> C3["Destroy CommandPool"]
        C3 --> C4["Destroy Framebuffers / Views / Swapchain"]
        C4 --> C5["Destroy Pipeline / Layout / RenderPass"]
        C5 --> C6["vkDestroyDevice"]
        C6 --> C7["Destroy Debug Messenger & Surface"]
        C7 --> C8["vkDestroyInstance & glfwTerminate"]
    end

    Init --> Cleanup
```

### Double-Buffered Frame Synchronization (`MAX_FRAMES_IN_FLIGHT = 2`)

```mermaid
sequenceDiagram
    participant CPU as CPU (currentFrame = 0 or 1)
    participant Swap as Swap Chain (imageIndex)
    participant GPU as GPU Graphics Queue

    CPU->>GPU: vkWaitForFences(inFlightFences[currentFrame])
    CPU->>Swap: vkAcquireNextImageKHR(signal: imageAvailableSemaphores[currentFrame])
    Swap-->>CPU: returns imageIndex
    CPU->>CPU: vkResetFences + recordCommandBuffer(imageIndex)
    CPU->>GPU: vkQueueSubmit(wait: imageAvailable[currentFrame], signal: renderFinished[imageIndex], fence: inFlightFences[currentFrame])
    CPU->>Swap: vkQueuePresentKHR(wait: renderFinished[imageIndex], imageIndex)
```

> [!IMPORTANT]
> **Why `renderFinishedSemaphores` is indexed by `imageIndex` (and NOT `currentFrame`)**:
> Newer Vulkan Validation Layers (SDK 1.4+) catch a classic `vulkan-tutorial.com` bug (`VUID-vkQueueSubmit-pSignalSemaphores-00067`). When there are e.g. 3 swapchain images and `MAX_FRAMES_IN_FLIGHT = 2`, reusing `renderFinishedSemaphores[currentFrame]` can attempt to signal a semaphore that `vkQueuePresentKHR` is still waiting on! Sizing `renderFinishedSemaphores` to `swapChainImages.size()` and indexing by `imageIndex` guarantees that semaphore is completely idle before reuse.

---

## 4. Chapter-by-Chapter Deep Dive (Implemented Baseline)

### 4.1 Setup: Base Code, Instance & Validation Layers

- **Window (`initWindow`)**: Calls `glfwInit()`, checks `glfwVulkanSupported()`, sets `GLFW_CLIENT_API = GLFW_NO_API` (disabling OpenGL), and registers `glfwSetFramebufferSizeCallback`.
- **Instance (`createInstance`)**:
  - Requests GLFW's required surface extensions via `glfwGetRequiredInstanceExtensions()`.
  - Enables `VK_KHR_portability_enumeration` automatically if present (required by MoltenVK on macOS).
  - In debug builds (`DEFAULT_ENABLE_VALIDATION_LAYERS = true`), checks `VK_LAYER_KHRONOS_validation`, falls back gracefully if missing, and chains a `VkDebugUtilsMessengerCreateInfoEXT` into `VkInstanceCreateInfo::pNext` via `populateDebugMessengerCreateInfo()`. This covers `vkCreateInstance` and `vkDestroyInstance` before/after the persistent `debugMessenger` exists.

### 4.2 Setup: Physical Devices, Queue Families & Logical Device

- **`findQueueFamilies()`**: Searches for a queue family with `VK_QUEUE_GRAPHICS_BIT` and surface presentation support (`vkGetPhysicalDeviceSurfaceSupportKHR`), preferring a single unified family when available.
- **`rateDeviceSuitability()`**: Filters out GPUs missing `VK_KHR_swapchain` or adequate surface formats/present modes, then awards `+1000` for discrete GPUs and `+500` for integrated GPUs.
- **`createLogicalDevice()`**: Deduplicates queue family indices with `std::set<uint32_t>`, attaches `VK_KHR_portability_subset` if advertised (MoltenVK spec requirement), and retrieves `graphicsQueue` and `presentQueue`.

### 4.3 Presentation: Window Surface, Swap Chain & Image Views

- **`chooseSwapSurfaceFormat()`**: Prefers `VK_FORMAT_B8G8R8A8_SRGB` + `VK_COLOR_SPACE_SRGB_NONLINEAR_KHR` for accurate gamma-corrected colors.
- **`chooseSwapPresentMode()`**: Prefers `VK_PRESENT_MODE_MAILBOX_KHR` (low-latency tear-free triple buffering) and falls back to `VK_PRESENT_MODE_FIFO_KHR` (guaranteed everywhere).
- **`chooseSwapExtent()`**: Uses `capabilities.currentExtent` unless it equals `UINT32_MAX`, in which case it clamps the actual pixel framebuffer dimensions (`glfwGetFramebufferSize`) between `minImageExtent` and `maxImageExtent`.
- **`createImageViews()`**: Creates a 2D color `VkImageView` for every `VkImage` owned by the swap chain.

### 4.4 Graphics Pipeline Basics & Render Passes

- **SPIR-V Shaders (`resolveShaderPath` + `readSpirvFile`)**:
  - `Makefile` compiles `shaders/*.vert` and `shaders/*.frag` using `glslc` (`-g` in debug, `-O` in release) into `build/<mode>/bin/shaders/*.spv`.
  - `readSpirvFile()` reads directly into `std::vector<uint32_t>` (guaranteeing 4-byte alignment) and verifies `SPIRV_MAGIC_NUMBER` (`0x07230203`).
- **Dynamic State**: `VK_DYNAMIC_STATE_VIEWPORT` and `VK_DYNAMIC_STATE_SCISSOR` let us resize the window without recreating `VkPipeline`.
- **Push Constants**: Sends elapsed time (`PushConstantData::time`) every frame directly inside the command buffer—ideal for < 128 bytes of fast per-frame/per-draw data.
- **Render Pass**: Clears color attachment 0 at `LOAD_OP_CLEAR`, stores pixels (`STORE_OP_STORE`), transitions `UNDEFINED -> COLOR_ATTACHMENT_OPTIMAL -> PRESENT_SRC_KHR`, and uses a `VK_SUBPASS_EXTERNAL` dependency at `VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT`.

### 4.5 Drawing: Framebuffers, Command Buffers, Sync & Swap Chain Recreation

- **`recreateSwapChain()`**:
  - Pauses in a `glfwWaitEvents()` loop if minimized (`0 x 0` framebuffer).
  - Calls `vkDeviceWaitIdle(device)`, tears down old framebuffers, `renderFinishedSemaphores`, image views, and swap chain via `cleanupSwapChain()`, then rebuilds them cleanly.
- **Fences vs. Semaphores**:
  - **Fence (`inFlightFences`)**: GPU-to-CPU sync so the CPU does not overwrite command buffers still running on the GPU.
  - **Semaphore (`imageAvailableSemaphores`, `renderFinishedSemaphores`)**: GPU-to-GPU queue ordering between swapchain acquire, graphics queue execution, and presentation.

---

## 5. Extending the Template (Remaining Chapters)

Search `src/` for `[Next Step` comments to jump straight to the exact hook points in `vulkan_app.cpp` and `shaders/`.

### 5.1 Chapter 3: Vertex, Staging & Index Buffers

1. Define a `Vertex` struct (in e.g. `include/vertex.hpp`) with static `getBindingDescription()` and `getAttributeDescriptions()` methods matching `layout(location = ...)` in `shaders/*.vert`.
2. Pass them into `VkPipelineVertexInputStateCreateInfo` inside `createGraphicsPipeline()`.
3. Add a reusable buffer helper using `findMemoryType()` (already provided in `include/vulkan_utils.hpp`!):
   - Create a CPU-visible staging buffer (`VK_BUFFER_USAGE_TRANSFER_SRC_BIT`, `VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT`), `vkMapMemory` + `std::memcpy` + `vkUnmapMemory`.
   - Create a fast GPU-local vertex/index buffer (`VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT`, `VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT`).
   - Copy via a one-time command buffer using `vkCmdCopyBuffer`.
4. In `recordCommandBuffer()`, bind with `vkCmdBindVertexBuffers` / `vkCmdBindIndexBuffer` and draw with `vkCmdDrawIndexed`.

### 5.2 Chapter 4: Uniform Buffers, Descriptors & GLM

1. **Install GLM** (two zero-friction ways):
   - System package / MSYS2 (`mingw-w64-ucrt-x86_64-glm`), then add `glm` to `PKG_CONFIG_PACKAGES` in `config.mk`, OR
   - Drop GLM headers into `include/vendor/glm/` (excluded from `make format` automatically by `FORMAT_EXCLUDE`).
2. **Add GLM Vulkan defines** in `config.mk`:
   ```makefile
   EXTRA_CPPFLAGS += -DGLM_FORCE_RADIANS -DGLM_FORCE_DEPTH_ZERO_TO_ONE
   ```
   - `GLM_FORCE_DEPTH_ZERO_TO_ONE` switches projection depth from OpenGL's `[-1, 1]` to Vulkan's `[0, 1]`.
   - Flip Y on your projection matrix: `ubo.proj[1][1] *= -1.0f;`, and set `frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE` + `cullMode = VK_CULL_MODE_BACK_BIT` in `createGraphicsPipeline()`.
3. Create per-frame persistently mapped uniform buffers (`MAX_FRAMES_IN_FLIGHT` copies), a `VkDescriptorSetLayout` (attached to `pipelineLayoutInfo`), a `VkDescriptorPool`, and `VkDescriptorSet`s bound with `vkCmdBindDescriptorSets()`.
4. Respect STD140 alignment rules in UBO structs (e.g., `alignas(16) glm::mat4 model;`).

### 5.3 Chapter 5: Texture Mapping (`stb_image.h`)

1. Drop `stb_image.h` into `include/vendor/stb_image.h`.
2. Create `src/stb_impl.cpp` containing:
   ```cpp
   #define STB_IMAGE_IMPLEMENTATION
   #include "vendor/stb_image.h"
   ```
   (The Makefile discovers and compiles `src/stb_impl.cpp` automatically.)
3. Load pixels via `stbi_load(..., STBI_rgb_alpha)`, stage into a buffer, create a `VkImage` (`VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT`), transition `UNDEFINED -> TRANSFER_DST_OPTIMAL -> SHADER_READ_ONLY_OPTIMAL` with `vkCmdPipelineBarrier`, create a `VkImageView` + `VkSampler`, and bind as a `VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER`.

### 5.4 Chapter 6: Depth Buffering

1. Query a supported depth format (`VK_FORMAT_D32_SFLOAT`, `VK_FORMAT_D32_SFLOAT_S8_UINT`, or `VK_FORMAT_D24_UNORM_S8_UINT`) via `vkGetPhysicalDeviceFormatProperties`.
2. Create a depth `VkImage` + `VkImageView` (`VK_IMAGE_ASPECT_DEPTH_BIT`), and recreate it inside `recreateSwapChain()` / `cleanupSwapChain()`.
3. Add the depth `VkAttachmentDescription` to `createRenderPass()`, attach its view to `createFramebuffers()`, add `VkPipelineDepthStencilStateCreateInfo` (`depthTestEnable = VK_TRUE`, `depthWriteEnable = VK_TRUE`, `depthCompareOp = VK_COMPARE_OP_LESS`) to `createGraphicsPipeline()`, and supply 2 clear values in `recordCommandBuffer()`.

### 5.5 Chapter 7: Loading 3D Models & Generating Mipmaps

- **Model Loading**: Drop `tiny_obj_loader.h` into `include/vendor/`, implement it in a single `.cpp`, and deduplicate vertices using `std::unordered_map<Vertex, uint32_t>`.
- **Mipmaps**: Request `mipLevels = floor(log2(max(width, height))) + 1`, include `VK_IMAGE_USAGE_TRANSFER_SRC_BIT`, and generate each level with `vkCmdBlitImage(..., VK_FILTER_LINEAR)` before transitioning every level to `VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL`.

### 5.6 Chapter 8: Multisampling (MSAA) & Compute Shaders

- **Multisampling (MSAA)**: Query `maxUsableSampleCount` from `VkPhysicalDeviceLimits::framebufferColorSampleCounts & framebufferDepthSampleCounts`, create an MSAA color image (`samples = msaaSamples`), and add a `pResolveAttachments` entry in `VkSubpassDescription` to resolve into the swap chain image.
- **Compute Shaders**: Drop any `.comp` shader into `shaders/` (e.g., `shaders/particles.comp`). The Makefile compiles it to `build/<mode>/bin/shaders/particles.comp.spv` automatically; bind it with `vkCreateComputePipelines` + `vkCmdDispatch` on a queue supporting `VK_QUEUE_COMPUTE_BIT`.

---

## 6. Modern Vulkan 1.3 / 1.4 Roadmap

Once you finish `vulkan-tutorial.com`, you can modernize the pipeline cleanly inside this template by bumping `apiVersion = VK_API_VERSION_1_3` in `createInstance()` and adopting:

1. **Dynamic Rendering (`VK_KHR_dynamic_rendering`)**: Replaces `VkRenderPass` and `VkFramebuffer` objects with lightweight `vkCmdBeginRendering()` / `vkCmdEndRendering()`.
2. **Synchronization2 (`VK_KHR_synchronization2`)**: Cleaner `VkImageMemoryBarrier2` and `vkCmdPipelineBarrier2` barriers with explicit 64-bit stage/access masks.
3. **Vulkan Memory Allocator (`vk_mem_alloc.h`)**: Drop VMA into `include/vendor/` to replace manual `vkAllocateMemory` calls (Vulkan limits total allocations via `maxMemoryAllocationCount`, so real engines sub-allocate from large blocks).
4. **Shader Reload / Profiling**: RenderDoc attaches directly to `build/debug/bin/<PROJECT>` and automatically displays GLSL source lines thanks to `DEBUG_SHADER_FLAGS ?= -g`.
