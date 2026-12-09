# `tests/` — Vulkan Unit & Integration Testing System (Pragmatic C++23)

This directory contains standalone unit test suites and test helper utilities.

Run all suites with:
```bash
make test
```

---

## How It Works

1. **Automated Test Suite Discovery**:
   - Every `tests/test_*.cpp` file compiles into its own executable in `build/<mode>/bin/test_<name>[.exe]`.
2. **Clean Separation from `main.cpp`**:
   - Test binaries link against all project `.cpp` files in `src/` **except** `src/main.cpp` (`MAIN_SRC`), giving tests direct access to `VulkanApp` and `vulkan_utils` without `main()` collisions.
3. **Shared Test Support Files**:
   - Any `.cpp` inside `tests/` not matching `test_*.cpp` is compiled and linked into every test executable.
4. **Runtime Library & Shader Access**:
   - Tests execute with copied DLLs/shared objects and compiled `.spv` shaders right beside them in `build/<mode>/bin/shaders/` (as well as `SHADER_OUT_DIR`).

---

## Built-in Test Framework (`tests/test_framework.hpp`)

| Macro | Description |
|---|---|
| `CHECK(cond)` | Fails if `cond` is false (continues running remaining checks). |
| `CHECK_EQ(expected, actual)` | Compares `expected == actual` and prints both values via `std::format` on mismatch. |
| `CHECK_NE(unexpected, actual)` | Compares `unexpected != actual` and prints the value if equal. |
| `CHECK_THROWS(expr)` | Passes if `expr` throws an exception derived from `std::exception`. |
| `CHECK_NO_THROW(expr)` | Fails if `expr` throws an exception derived from `std::exception`. |
| `RUN_TEST(fn)` | Runs `void fn()` and prints `PASS` or `FAIL`. |
| `TEST_REPORT()` | Prints summary counts and returns `0` on success or `1` on failure. |

---

## Included Suite: `tests/test_vulkan.cpp`

1. **Pure Unit Tests (no GPU or display required)**:
   - `testVkResultToString` — verifies `vkResultToString()` and `checkVkResult()` success/throw behavior.
   - `testQueueFamilyIndices` — checks `QueueFamilyIndices::isComplete()` state transitions.
   - `testChooseSwapSurfaceFormat` — verifies `B8G8R8A8_SRGB` preference, fallback, and empty-span error.
   - `testChooseSwapPresentMode` — verifies `MAILBOX_KHR` preference, `FIFO_KHR` fallback, and empty-span error.
   - `testChooseSwapExtent` — verifies fixed extent preservation and `UINT32_MAX` clamping.
   - `testSpirvShaderLoading` — resolves & reads `triangle.vert.spv` and `triangle.frag.spv`, checks `SPIRV_MAGIC_NUMBER` (`0x07230203`), and verifies error handling on missing shaders.
2. **Headless Vulkan & GLFW Integration Tests** *(gracefully skip if no display or Vulkan ICD exists)*:
   - `testGlfwVulkanSupport`
   - `testVulkanInstanceLifecycle`
   - `testPhysicalDeviceEnumeration`

Run this suite individually with:
```bash
make run-test_vulkan
```

---

## AddressSanitizer / LeakSanitizer Suppressions (`tests/lsan.supp`)

When running `make test SANITIZE=address,undefined` on Linux, system Vulkan loaders (`libvulkan.so.1`) and Mesa software ICDs (`llvmpipe` / Lavapipe) perform one-time `pthread_once` allocations that are not freed before `dlclose()`/process exit. [`tests/lsan.supp`](lsan.supp) suppresses only leaks originating inside those third-party driver/windowing libraries (automatically applied via `LSAN_OPTIONS` by the `Makefile`), keeping LeakSanitizer active for all project C++ code.
