# Vulkan C++23 Project Template

A professional, cross-platform, zero-friction **Pragmatic C++23** Vulkan starter template designed for learning Vulkan and building graphics engines, demos, and games, modeled on the build architecture of [C-Template](https://github.com/joshua-cislini/C-Template.git) and the coding conventions and lifecycle structure of [vulkan-tutorial.com](https://vulkan-tutorial.com/).

It ships with a clean, extensively documented **Hello Triangle** Vulkan renderer (`VulkanApp` + `vulkan_utils`) featuring automated GLSL-to-SPIR-V shader compilation with `#include` dependency tracking, RAII + exception lifecycle management, validation layers, dynamic viewport/scissor state, `VUID-00067`-safe per-image semaphore synchronization, and turnkey VS Code & CI tooling.

Compiles out of the box on **Windows** (MSYS2 UCRT64, native `cmd.exe`, PowerShell, Git Bash, or LunarG Vulkan SDK), **Linux**, and **macOS** (MoltenVK) using **GNU Make**, **GCC (`g++`)** or **Clang (`clang++`)**, **`glslc`**, **`clangd`**, **GDB/LLDB**, and **VS Code**.

> [!TIP]
> **Learning Vulkan?** Read the full [Vulkan Learning & Extension Guide](docs/VULKAN_GUIDE.md), which maps every single chapter of `vulkan-tutorial.com` onto this template (from Instance & Validation Layers through Vertex/Index/Uniform Buffers, Textures, Depth Buffering, Models, Mipmaps, MSAA, and Compute Shaders).

---

## Table of Contents

1. [Quick Start](#quick-start)
2. [Start Your Project in 30 Seconds](#start-your-project-in-30-seconds)
3. [Starter Guide: Making It Your Project](#starter-guide-making-it-your-project)
4. [Key Features](#key-features)
5. [Project Structure](#project-structure)
6. [Prerequisites & Toolchain Setup](#prerequisites--toolchain-setup)
7. [Configuration Guide (`config.mk`)](#configuration-guide-configmk)
8. [Architecture Overview](#architecture-overview)
9. [Automatic Shader Pipeline (`shaders/`)](#automatic-shader-pipeline-shaders)
10. [Drop-In Dependency Architecture](#drop-in-dependency-architecture)
11. [Unit & Headless Testing System](#unit--headless-testing-system)
12. [Code Quality & Tooling](#code-quality--tooling)
13. [Visual Studio Code Integration](#visual-studio-code-integration)
14. [Continuous Integration (GitHub Actions)](#continuous-integration-github-actions)
15. [Make Targets Reference](#make-targets-reference)
16. [Troubleshooting & FAQ](#troubleshooting--faq)
17. [License](#license)

---

## Quick Start

Clone or use this template, then open a terminal in the project directory:

```bash
# 1. Build in debug mode (compiles C++23 sources + GLSL shaders with -g)
make

# 2. Run the Vulkan application (press ESC or close window to exit)
make run

# 3. Run the unit and headless Vulkan test suites
make test

# 4. Build and run in release mode (-O2, -O shaders, validation layers off)
make release run
```

> **Windows Note**: Invoke `mingw32-make` directly from `cmd.exe` or PowerShell (or alias `make` to `mingw32-make`). All targets and flags work identically.

---

## Start Your Project in 30 Seconds

1. **Rename your app** (optional): By default, the binary inherits the project folder name. To set an explicit name/version, edit `PROJECT` and `VERSION` in [`config.mk`](config.mk).
2. **Customize startup settings**: Edit `AppConfig` in [`src/main.cpp`](src/main.cpp) (window size, title, clear color, shader paths, validation layers) or pass CLI flags:
   ```bash
   make run ARGS="--width 1280 --height 720"
   ```
3. **Follow the extension signposts**: Search `src/` and `shaders/` for `[Next Step` comments or open [`docs/VULKAN_GUIDE.md`](docs/VULKAN_GUIDE.md) to add vertex buffers, GLM matrices, textures, depth buffering, and 3D models.

---

## Starter Guide: Making It Your Project

The build system is a zero-maintenance engine: as you add, rename, or reorganize files, it automatically discovers and compiles them without requiring Makefile edits.

### 1. Adding Your Own C++ Source Code
* **Add `.cpp` files** in [`src/`](src/) or any subdirectory (e.g., `src/renderer/camera.cpp`, `src/scene/mesh.cpp`). The Makefile recursively scans `src/` and compiles every file.
* **Add `.hpp` headers** in [`include/`](include/) or alongside your implementation in `src/`. All subdirectories under `include/` and `src/` are automatically passed via `-I`:
  ```cpp
  #include "vulkan_app.hpp"
  #include "vulkan_utils.hpp"
  ```
* **Use `VulkanApp` and `vulkan_utils`**: [`vulkan_app.hpp`](include/vulkan_app.hpp) + [`vulkan_app.cpp`](src/vulkan_app.cpp) implement the complete `vulkan-tutorial.com` pipeline; [`vulkan_utils.hpp`](include/vulkan_utils.hpp) + [`vulkan_utils.cpp`](src/vulkan_utils.cpp) provide reusable, unit-tested helpers (`checkVkResult`, `findQueueFamilies`, `querySwapChainSupport`, `findMemoryType`, `readSpirvFile`, etc.).

### 2. Adding & Customizing Shaders
* Drop any GLSL shader into [`shaders/`](shaders/) (`.vert`, `.frag`, `.comp`, `.geom`, `.tesc`, `.tese`, `.mesh`, `.task`, `.rgen`, `.rmiss`, `.rchit`, `.rahit`, `.rint`, `.rcall`).
* Shaders are incrementally compiled with `glslc` (tracking `#include` dependencies via `-MD -MF`) into `build/<mode>/bin/shaders/<path>.spv`.
* Recompile shaders standalone anytime with `make shaders`.

### 3. Adding Third-Party Libraries
* **Header-only / vendored headers** (e.g., GLM, VMA `vk_mem_alloc.h`, `stb_image.h`, `tiny_obj_loader.h`):
  Drop them into [`include/vendor/`](include/). They are immediately `#include`-able and automatically excluded from `make format` and `clang-tidy` via `FORMAT_EXCLUDE` and `.clang-tidy`.
* **Precompiled static or import libraries** (`.a`, `.lib`, `.dll.a`):
  Drop them into [`lib/`](lib/). The Makefile automatically detects and links them using order-independent groups (`-Wl,--start-group ... -Wl,--end-group`).
* **Runtime DLLs / shared objects** (`.dll`, `.so`, `.dylib`):
  Drop them into [`bin/`](bin/) or [`lib/`](lib/). They are automatically copied next to your executable in `build/<mode>/bin/`.
* **System packages (`pkg-config`)**:
  Append package names to `PKG_CONFIG_PACKAGES` in [`config.mk`](config.mk) (e.g., `PKG_CONFIG_PACKAGES ?= vulkan glfw3 glm`).

### 4. Adding Unit & Integration Tests
* Create a new file in [`tests/`](tests/) matching `test_*.cpp` (e.g., `tests/test_math.cpp`).
* Each test file compiles into an isolated executable linked against your `src/` modules (excluding `src/main.cpp`).
* Run all tests with `make test` or a single suite with `make run-test_vulkan`.

### 5. Building for Production / Release
* Run `make release` to build with `-O2 -DNDEBUG -s`, `-O` optimized SPIR-V shaders, and validation layers disabled by default.
* Output binaries, compiled `.spv` shaders, and runtime DLLs are self-contained inside `build/release/bin/`.

---

## Key Features

- **Pragmatic C++23 Design**:
  Deterministic RAII + `std::runtime_error` error handling (matching `vulkan-tutorial.com`), `std::source_location` error diagnostics (`checkVkResult`), `std::span`, `std::optional`, `std::filesystem`, and `std::format`, without heavy template bloat.
- **`vulkan-tutorial.com` Conventions & Complete Baseline**:
  `PascalCase` structs/classes, `camelCase` methods/variables, GLFW `GLFW_NO_API` windowing, debug messenger chained into `VkInstanceCreateInfo::pNext`, GPU suitability scoring, swap chain creation & resize/minimize recreation, render pass, dynamic viewport & scissor, push constant animation, and `MAX_FRAMES_IN_FLIGHT = 2`.
- **Validation-Clean Synchronization (`VUID-00067` Fixed)**:
  `renderFinishedSemaphores` is sized to `swapChainImages.size()` and indexed by `imageIndex` (not `currentFrame`), preventing semaphore reuse hazards caught by Vulkan SDK 1.4+ validation layers.
- **Mode-Aware Shader Pipeline (`shaders/`)**:
  Debug builds compile shaders with `-g` (for RenderDoc debugging) and release builds compile with `-O`. Includes automatic `#include` dependency tracking (`-MD -MF`) and `-DSHADER_OUT_DIR` isolation between debug and release builds.
- **Single Configuration Point (`config.mk`)**:
  Auto-detects `VULKAN_SDK`, `pkg-config` (`vulkan glfw3`), Homebrew on macOS, and platform `FALLBACK_LDLIBS`, while keeping `LDLIBS` always appended for user system libraries.
- **Zero-Friction Drop-In Architecture (`include/`, `lib/`, `bin/`)**:
  Automatic header path discovery, order-independent library linking, `lib/.clang-format` protection, and runtime DLL deployment.
- **Unit & Headless Vulkan Testing (`make test`)**:
  `tests/test_vulkan.cpp` tests `vulkan_utils` pure logic, SPIR-V loading/magic verification, and headless GLFW/Vulkan initialization.
- **Dynamic `compile_commands.json` + Code Quality**:
  Regenerated automatically from Makefile flags on every build for `clangd` and `clang-tidy`, paired with clean `C-Template`-aligned `.clang-format` and `.clang-tidy` rules.
- **Cross-Platform CI Matrix**:
  GitHub Actions workflow covering Ubuntu (GCC & Clang + Mesa Lavapipe + ASan/UBSan), macOS (Clang + MoltenVK), Windows (MSYS2 UCRT64 + Lavapipe), and `clang-format` enforcement.

---

## Project Structure

Each directory contains a dedicated `README.md` detailing its conventions, discovery rules, and best practices:

```text
.
├── config.mk                 # Project identity, C++23 flags, and configuration (edit this for your project)
├── Makefile                  # Portable C++23 & SPIR-V build engine (modeled after C-Template)
├── compile_commands.json     # Clang compilation database (auto-generated on build)
├── .clang-format             # Code formatting rules (LLVM-based, 4-column tabs, 100-col limit)
├── .clang-tidy               # Static analysis rules tailored for Pragmatic C++23 & Vulkan
├── .gitattributes            # LF line endings and binary file handling
├── .gitignore                # Ignores build outputs, caches, and system files
├── LICENSE                   # MIT License
│
├── docs/
│   └── VULKAN_GUIDE.md       # Complete vulkan-tutorial.com companion & extension guide
│
├── src/                      # [README] Application C++23 source code (add your .cpp files here)
│   ├── main.cpp              # Entry point: CLI parsing, AppConfig setup, top-level try/catch
│   ├── vulkan_app.cpp        # VulkanApp lifecycle & renderer (vulkan-tutorial.com baseline)
│   ├── vulkan_utils.cpp      # Reusable Vulkan queries, SPIR-V loader, and debug helpers
│   └── README.md             # Guide: source organization and engine lifecycle
│
├── include/                  # [README] Public interface headers (add .hpp files; put 3rd-party in vendor/)
│   ├── vulkan_app.hpp        # AppConfig & VulkanApp class declaration
│   ├── vulkan_utils.hpp      # QueueFamilyIndices, SwapChainSupportDetails, and helper APIs
│   └── README.md             # Guide: header inclusion, API contracts, drop-in C++ libraries
│
├── shaders/                  # [README] GLSL shader source files (.vert, .frag, .comp, ...)
│   ├── triangle.vert         # Bufferless NDC vertex shader (with extension comments)
│   ├── triangle.frag         # Push-constant animated fragment shader
│   └── README.md             # Guide: shader stages, glslc flags, #include tracking
│
├── lib/                      # [README] Drop-in static & import libraries (.a, .lib, .dll.a, .so, .dylib)
│   ├── .clang-format         # Disables formatting inside third-party library drops
│   └── README.md             # Guide: auto-linking, smart selection, order-independent linking
│
├── bin/                      # [README] Drop-in runtime dynamic libraries (.dll, .so, .dylib)
│   └── README.md             # Guide: automatic deployment to build/<mode>/bin, rpath handling
│
├── tests/                    # [README] Standalone unit test suites (add test_*.cpp files here)
│   ├── test_framework.hpp    # Minimal, dependency-free C++23 test assertion macros
│   ├── test_vulkan.cpp       # Unit tests (vulkan_utils, SPIR-V) + headless Vulkan integration tests
│   └── README.md             # Guide: writing tests, running suites, custom frameworks
│
├── build/                    # Generated automatically during compilation (ignored by git)
│   ├── debug/                # Debug artifacts (-g3 -O0 -DDEBUG, validation layers, -g shaders)
│   │   ├── bin/              # Executables, test runners, shaders/*.spv, and copied runtime DLLs
│   │   └── obj/              # Object (.o), C++ dep (.d), and shader dep (.d) files
│   └── release/              # Release artifacts (-O2 -DNDEBUG -s, -O shaders)
│       ├── bin/
│       └── obj/
│
├── .vscode/                  # [README] Turnkey Visual Studio Code configuration
│   ├── extensions.json       # Recommended extensions (clangd, cpptools, makefile-tools, shader)
│   ├── launch.json           # F5 debug launcher (GDB/LLDB, integrated & external console)
│   ├── settings.json         # clangd language server, format-on-save, shader associations
│   ├── tasks.json            # Build, test, shaders, clean, format, tidy, and configure tasks
│   └── README.md             # Guide: VS Code tasks, debugging profiles, MSYS2 PATH injection
│
└── .github/                  # GitHub Actions configuration
    └── workflows/            # [README] Multi-OS matrix CI
        ├── ci.yml            # Workflow definition (Linux, macOS, Windows UCRT64, ASan/UBSan)
        └── README.md         # Guide: CI matrix, reproducible local checks, pull request gate
```

---

## Prerequisites & Toolchain Setup

### Windows (MSYS2 UCRT64 — Recommended)

1. Download and install [MSYS2](https://www.msys2.org/).
2. Open the **MSYS2 UCRT64** terminal and install the required tools:
   ```bash
   pacman -S --needed \
       mingw-w64-ucrt-x86_64-gcc \
       mingw-w64-ucrt-x86_64-gdb \
       mingw-w64-ucrt-x86_64-make \
       mingw-w64-ucrt-x86_64-vulkan-loader \
       mingw-w64-ucrt-x86_64-vulkan-headers \
       mingw-w64-ucrt-x86_64-vulkan-validation-layers \
       mingw-w64-ucrt-x86_64-shaderc \
       mingw-w64-ucrt-x86_64-glfw \
       mingw-w64-ucrt-x86_64-clang-tools-extra
   ```
3. Add `C:\msys64\ucrt64\bin` and `C:\msys64\usr\bin` to your Windows `PATH` environment variable.
4. On Windows command prompts, invoke `mingw32-make` directly (or alias `make` to `mingw32-make`).

> [!NOTE]
> **LunarG Vulkan SDK Support**: If you install the official [LunarG Vulkan SDK](https://vulkan.lunarg.com/), `config.mk` automatically detects the `VULKAN_SDK` environment variable and adds its `Include`/`Lib` paths.

### Linux (Debian / Ubuntu)

```bash
sudo apt update
sudo apt install build-essential g++ gdb clangd clang-format clang-tidy \
                 libvulkan-dev vulkan-validationlayers vulkan-tools \
                 libglfw3-dev glslc mesa-vulkan-drivers
```

### Linux (Arch / Manjaro)

```bash
sudo pacman -S base-devel gcc gdb clang vulkan-devel vulkan-validation-layers glfw shaderc
```

### macOS (Homebrew / MoltenVK)

```bash
brew install make llvm pkg-config vulkan-headers vulkan-loader vulkan-validationlayers molten-vk glfw shaderc
```

---

## Configuration Guide (`config.mk`)

All project settings live in [`config.mk`](config.mk). Every variable uses `?=` so it can be overridden from the command line (e.g., `make CXX=clang++ BUILD=release WERROR=1`).

| Variable | Default Value | Description |
|---|---|---|
| `PROJECT` | Current folder name | Output binary name. Spaces are automatically converted to underscores. |
| `VERSION` | `0.1.0` | Injected into preprocessor as `PROJECT_VERSION=\"...\"`. |
| `PROJECT_TYPE` | `executable` | Target type: `executable`, `static`, or `shared`. |
| `BUILD` | `debug` | Default build mode: `debug` (validation layers + `-g` shaders) or `release` (`-O2`, `-O` shaders). |
| `CXX` | `g++` | C++ compiler (`g++`, `clang++`, or cross-compilation triple). |
| `CXX_STANDARD` | `c++23` | C++ language standard: `c++23`, `c++20`, `c++17`. |
| `WARNINGS` | `-Wall -Wextra ...` | Strict compilation warning flags. |
| `WERROR` | `0` | When set to `1`, treats all warnings as fatal errors (recommended for CI). |
| `DEBUG_CXXFLAGS` | `-g3 -O0 -DDEBUG` | Applied in debug mode (activates validation layers by default). |
| `RELEASE_CXXFLAGS` | `-O2 -DNDEBUG` | Applied in release mode (optimizations enabled). |
| `DEBUG_SHADER_FLAGS` | `-g` | Shader compiler flags in debug mode (source debug info for RenderDoc). |
| `RELEASE_SHADER_FLAGS` | `-O` | Shader compiler flags in release mode (SPIR-V size/speed optimization). |
| `EXTRA_SHADER_FLAGS` | *(empty)* | Extra `glslc` flags (e.g., `--target-env=vulkan1.3 -Ishaders/include`). |
| `GLSLC` | `glslc` | Path to the Google `glslc` shader compiler. |
| `PKG_CONFIG_PACKAGES` | `vulkan glfw3` | Packages queried via `pkg-config`. |
| `LDLIBS` | *(empty)* | System libraries **always** linked (even when `pkg-config` succeeds). |
| `FALLBACK_LDLIBS` | Platform-specific | Used only if `pkg-config` fails (`-lvulkan-1 -lglfw3 -lgdi32` on Windows). |
| `FORMAT_EXCLUDE` | `$(INC_DIR)/vendor/%` | Files excluded from `make format` and `make format-check`. |
| `SRC_DIR` / `INC_DIR` / `SHADER_DIR` / `LIB_DIR` / `BIN_DIR` / `TEST_DIR` / `BUILD_DIR` | `src` / `include` / `shaders` / `lib` / `bin` / `tests` / `build` | Directory layout scanned by the Makefile. |

---

## Architecture Overview

1. **Application Layer ([`main.cpp`](src/main.cpp) & [`vulkan_app.hpp`](include/vulkan_app.hpp))**:
   Parses CLI flags (`--width`, `--height`, `--validation`, `--no-validation`), configures `AppConfig`, and runs `VulkanApp::run()` inside a top-level `try / catch (const std::exception &)`.
2. **Lifecycle & Rendering ([`vulkan_app.cpp`](src/vulkan_app.cpp))**:
   Follows `vulkan-tutorial.com`'s exact progression (`initWindow` → `initVulkan` → `mainLoop` → `cleanup`) with RAII cleanup in `~VulkanApp()`.
3. **Stateless Utilities ([`vulkan_utils.hpp`](include/vulkan_utils.hpp) & [`vulkan_utils.cpp`](src/vulkan_utils.cpp))**:
   Provides `checkVkResult`, `QueueFamilyIndices`, `SwapChainSupportDetails`, swap chain selectors, `findMemoryType`, `resolveShaderPath`, 4-byte-aligned `readSpirvFile`, and debug messenger proxy loaders.

For full diagrams and chapter-by-chapter extension recipes, see [`docs/VULKAN_GUIDE.md`](docs/VULKAN_GUIDE.md).

---

## Automatic Shader Pipeline (`shaders/`)

1. **Drop-in GLSL**: Place `.vert`, `.frag`, `.comp`, etc. files anywhere under `shaders/`.
2. **Incremental Compilation & `#include` Tracking**: `glslc` compiles only modified shaders (and shaders whose `#include`d `.glsl` headers changed via `-MD -MF`) into `build/<mode>/bin/shaders/<name>.<stage>.spv`.
3. **Runtime Resolution**: `resolveShaderPath()` searches relative paths, `<executableDir>/shaders/`, `shaders/`, and the mode-exact `-DSHADER_OUT_DIR` macro.

---

## Drop-In Dependency Architecture

- **Headers (`include/` and `src/`)**: Every subdirectory is added to `-I`. Put third-party headers in `include/vendor/` to keep them untouched by `clang-format` and `clang-tidy`.
- **Static & Import Libraries (`lib/`)**: Discovers `.a`, `.lib`, `.dll.a`, `.so`, `.dylib` and auto-links with `-Wl,--start-group ... -Wl,--end-group`.
- **Runtime Shared Libraries (`bin/` and `lib/`)**: Copies `.dll`, `.so`, `.dylib` into `build/<mode>/bin/`.

---

## Unit & Headless Testing System

```bash
make test
```

- Every `tests/test_*.cpp` file compiles into its own executable in `build/<mode>/bin/` linked against `src/*.cpp` (excluding `src/main.cpp`).
- [`tests/test_framework.hpp`](tests/test_framework.hpp) provides `CHECK`, `CHECK_EQ` (prints expected/actual values), `CHECK_NE`, `CHECK_THROWS`, `CHECK_NO_THROW`, `RUN_TEST`, and `TEST_REPORT`.
- [`tests/test_vulkan.cpp`](tests/test_vulkan.cpp) runs pure unit tests on `vulkan_utils` + SPIR-V shader validation + headless GLFW/Vulkan capability tests.

---

## Code Quality & Tooling

- **`make format` / `make format-check`**: Formats project C++ files using [`.clang-format`](.clang-format) (`LLVM` base, 4-column tabs, 100-col limit, `SpaceBeforeParens: Never`).
- **`make tidy`**: Runs `clang-tidy` using [`.clang-tidy`](.clang-tidy) against the auto-generated `compile_commands.json`.

---

## Visual Studio Code Integration

Open the folder in VS Code (`code .`):
- **IntelliSense**: Powered by **clangd** + `compile_commands.json` (auto-generated on folder open).
- **Shortcuts**: `Ctrl + Shift + B` (Build), `F5` (Debug with GDB/LLDB), `Ctrl + F5` (Run).
- See [`.vscode/README.md`](.vscode/README.md) for details.

---

## Continuous Integration (GitHub Actions)

Multi-platform CI in [`.github/workflows/ci.yml`](.github/workflows/ci.yml) tests Ubuntu (`g++`, `clang++`, Lavapipe, ASan+UBSan), macOS (`clang++`, MoltenVK), Windows (`MSYS2 UCRT64`, Lavapipe), and `clang-format`. See [`.github/workflows/README.md`](.github/workflows/README.md).

---

## Make Targets Reference

| Target | Description | Example Command |
|---|---|---|
| `all` *(default)* | Build application and compile all shaders in debug mode | `make` |
| `release` | Build optimized release binary without validation layers | `make release` |
| `shaders` | Compile GLSL shaders in `shaders/` to SPIR-V | `make shaders` |
| `run` | Build and execute the application | `make run ARGS="--width 1280"` |
| `test` | Build and run all test suites in `tests/` | `make test` |
| `clean` | Delete the `build/` directory | `make clean` |
| `rebuild` | Clean and rebuild everything | `make rebuild` |
| `format` | Format all project source and header files | `make format` |
| `format-check` | Check formatting compliance without editing | `make format-check` |
| `tidy` | Run `clang-tidy` static analysis | `make tidy` |
| `info` | Display detected toolchains, flags, shaders, and libraries | `make info` |
| `help` | Print Makefile usage and variable summary | `make help` |
| `run-<test_name>` | Build and execute a single test suite | `make run-test_vulkan` |

---

## Troubleshooting & FAQ

### 1. `Vulkan is not supported by the local graphics driver or loader`
Update your GPU driver (NVIDIA, AMD, or Intel), or install a software Vulkan ICD such as Mesa Lavapipe (`mingw-w64-ucrt-x86_64-mesa` on Windows MSYS2 / `mesa-vulkan-drivers` on Linux) for headless VMs.

### 2. Validation layer warning (`VK_LAYER_KHRONOS_validation is not installed`)
Debug builds enable validation layers by default and warn if missing. Install them via:
* **Windows**: LunarG Vulkan SDK or `pacman -S mingw-w64-ucrt-x86_64-vulkan-validation-layers` in MSYS2.
* **Linux**: `sudo apt install vulkan-validationlayers`.
* **macOS**: `brew install vulkan-validationlayers` or LunarG macOS SDK.

### 3. `glslc: command not found`
Install `shaderc` / LunarG Vulkan SDK (`mingw-w64-ucrt-x86_64-shaderc`, `sudo apt install glslc`, or `brew install shaderc`).

### 4. `make: command not found` on Windows
Run `mingw32-make` instead of `make` (or create a shell alias).

---

## License

Licensed under the [MIT License](LICENSE). You are free to use, modify, and distribute this template in open-source and proprietary projects.
