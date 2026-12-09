# `src/` — Application and Vulkan Source Code (Pragmatic C++23)

This directory contains the C++23 implementation files (`.cpp`) and private headers (`.hpp`) for the Vulkan application.

---

## How It Works

The build system (`Makefile`) automatically discovers and compiles code in `src/` without any manual edits:

1. **Recursive Source Discovery**:
   - Every `.cpp`, `.cxx`, or `.cc` file in `src/` or any nested subdirectory (e.g., `src/renderer/`, `src/scene/`) is compiled into `build/<mode>/obj/src/...`.
2. **Automatic Internal Header Inclusion**:
   - `src/` and all its subdirectories are automatically added to `-I`, so internal headers can be included cleanly (e.g., `#include "renderer/camera.hpp"`).
3. **Application Entry Point (`src/main.cpp`)**:
   - Designated via `MAIN_SRC ?= $(SRC_DIR)/main.cpp` in `config.mk`.
   - Compiled and linked for `make` / `make run`, and **automatically excluded** during `make test` and library builds (`PROJECT_TYPE=static|shared`).
4. **Injected Preprocessor Macros**:
   - `PROJECT_NAME` and `PROJECT_VERSION` (from `config.mk`).
   - `SHADER_OUT_DIR` (exact `build/<mode>/bin/shaders` directory for the active build mode).
   - `DEBUG` (debug mode) or `NDEBUG` (release mode).

---

## Included Files

```text
src/
├── main.cpp           # CLI flags (--width, --height, --validation), AppConfig, top-level try/catch
├── vulkan_app.cpp     # VulkanApp lifecycle & renderer (following vulkan-tutorial.com)
├── vulkan_utils.cpp   # Reusable Vulkan queries, SPIR-V loader, and debug helpers
└── README.md          # This guide
```

### 1. `main.cpp` — Entry Point
- Parses `--help`, `--version`, `--width <N>`, `--height <N>`, `--validation`, and `--no-validation`.
- Populates `AppConfig` (including `executableDir` from `argv[0]`).
- Runs `VulkanApp::run()` inside `try { ... } catch (const std::exception &)`, while `~VulkanApp()` guarantees cleanup even if initialization fails halfway.

### 2. `vulkan_app.cpp` — `VulkanApp` Implementation
- Follows `vulkan-tutorial.com`'s structure (`initWindow` → `initVulkan` → `mainLoop` → `cleanup`) and `camelCase` method naming.
- Fixes `VUID-vkQueueSubmit-pSignalSemaphores-00067` by sizing `renderFinishedSemaphores` per swapchain image and indexing by `imageIndex`.
- Contains `[Next Step — vulkan-tutorial.com: ...]` signposts wherever new features (vertex buffers, UBOs, textures, depth buffers) plug in.

### 3. `vulkan_utils.cpp` — Reusable Helpers
- Implements `vkResultToString`, `checkVkResult` (with `std::source_location`), `chooseSwapSurfaceFormat`, `chooseSwapPresentMode`, `chooseSwapExtent`, `resolveShaderPath`, 4-byte-aligned `readSpirvFile`, `createShaderModule`, `findQueueFamilies`, `querySwapChainSupport`, `findMemoryType`, and `VK_EXT_debug_utils` proxy loaders.

---

## Extending `src/`

As your engine grows, split subsystems into subdirectories such as `src/renderer/`, `src/scene/`, or `src/assets/`. The Makefile will compile them and link them into both your app and `make test` suites automatically. See [`docs/VULKAN_GUIDE.md`](../docs/VULKAN_GUIDE.md) for step-by-step instructions.
