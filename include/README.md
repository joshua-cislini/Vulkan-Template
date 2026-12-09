# `include/` — Public Interface & Third-Party Headers (Pragmatic C++23)

This directory holds public `.hpp` headers for the project and optional drop-in third-party header libraries.

---

## How It Works

1. **Recursive Include Path Discovery**:
   - The `Makefile` scans `include/` and all nested subdirectories and passes each one via `-I<path>`.
   - Those exact paths are written to `compile_commands.json` so **clangd** and **clang-tidy** stay in sync automatically.
2. **Third-Party Vendor Isolation (`include/vendor/`)**:
   - Place third-party headers (e.g., `include/vendor/glm/`, `include/vendor/stb_image.h`, `include/vendor/vk_mem_alloc.h`, `include/vendor/tiny_obj_loader.h`) inside `include/vendor/`.
   - `config.mk` excludes `$(INC_DIR)/vendor/%` via `FORMAT_EXCLUDE`, and `.clang-tidy` ignores `include/vendor/`, so `make format-check` and `make tidy` never complain about external code.

---

## Included Headers

### 1. [`include/vulkan_app.hpp`](vulkan_app.hpp)
Defines `AppConfig` and `VulkanApp`:

```cpp
#include "vulkan_app.hpp"

int main() {
    AppConfig config{
        .width = 1280,
        .height = 720,
        .title = "My Vulkan Engine",
    };

    VulkanApp app(config);
    app.run(); // initWindow -> initVulkan -> mainLoop -> cleanup (+ RAII destructor)
}
```

### 2. [`include/vulkan_utils.hpp`](vulkan_utils.hpp)
Defines reusable, unit-testable types and utilities aligned with `vulkan-tutorial.com`:
- `checkVkResult()` & `vkResultToString()`
- `QueueFamilyIndices` & `findQueueFamilies()`
- `SwapChainSupportDetails`, `querySwapChainSupport()`, `chooseSwapSurfaceFormat()`, `chooseSwapPresentMode()`, `chooseSwapExtent()`
- `resolveShaderPath()`, `readSpirvFile()`, `createShaderModule()`
- `findMemoryType()` (ready for vertex/index/uniform/staging buffers and textures)
- `createDebugUtilsMessengerEXT()`, `destroyDebugUtilsMessengerEXT()`, `populateDebugMessengerCreateInfo()`

---

## Single-Header Implementation Pattern

For header-only libraries requiring an implementation macro (like `stb_image.h`, `tiny_obj_loader.h`, or `vk_mem_alloc.h`), drop the header in `include/vendor/` and add a small `.cpp` file in `src/` (e.g., `src/vma_impl.cpp`):

```cpp
#define VMA_IMPLEMENTATION
#include "vendor/vk_mem_alloc.h"
```
