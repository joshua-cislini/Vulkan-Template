# `.github/workflows/` — Continuous Integration (CI) Automation

This directory contains GitHub Actions workflows that automatically build, test, compile shaders, sanitize, and format-check the Vulkan C++23 project across all major operating systems on every push and pull request.

---

## Workflow Overview: [`ci.yml`](ci.yml)

Triggers on every `push`, `pull_request`, and manual `workflow_dispatch`:

```mermaid
flowchart TD
    trigger(["Git Push / PR"]) --> unix["Unix Matrix Build<br/>(Ubuntu & macOS)"]
    trigger --> windows["Windows Build<br/>(MSYS2 UCRT64)"]
    trigger --> format["Format Compliance<br/>(clang-format)"]

    subgraph unix["Unix Matrix"]
        u1["Ubuntu + g++ / clang++ + Lavapipe"]
        u2["Ubuntu ASan + UBSan"]
        u3["macOS + clang++ + MoltenVK"]
    end

    subgraph windows["Windows UCRT64"]
        w1["Debug Build + Shaders (WERROR=1)"]
        w2["Headless Vulkan Tests (Lavapipe)"]
        w3["Release Build + Tests"]
    end

    subgraph format["Style Check"]
        f1["make format-check"]
    end
```

---

## Job Details

### 1. `unix` (Ubuntu & macOS Matrix)
- **Linux**: Installs `g++`, `clang`, `libvulkan-dev`, `libglfw3-dev`, `glslc`, `mesa-vulkan-drivers` (Lavapipe software Vulkan ICD), `vulkan-tools`, and `xvfb`. Runs:
  1. `make CXX=<cxx> WERROR=1`
  2. `xvfb-run --auto-servernum make test CXX=<cxx> WERROR=1`
  3. `xvfb-run --auto-servernum make test CXX=<cxx> WERROR=1 SANITIZE=address,undefined BUILD_DIR=build-asan` (uses [`tests/lsan.supp`](../../tests/lsan.supp) via `LSAN_OPTIONS` to suppress one-time Mesa Lavapipe / `libvulkan.so.1` driver allocations while still checking all project C++ code for leaks)
  4. `make release CXX=<cxx> WERROR=1`
- **macOS**: Installs `pkg-config`, `vulkan-headers`, `vulkan-loader`, `molten-vk`, `glfw`, `shaderc`, then runs debug build, MoltenVK tests, and release build with `CXX=clang++ WERROR=1`.

### 2. `windows` (MSYS2 UCRT64)
- Sets up MSYS2 `UCRT64` with GCC, `make`, `vulkan-loader`, `vulkan-headers`, `shaderc`, `glfw`, and `mesa` (Lavapipe), then runs `mingw32-make WERROR=1`, `mingw32-make test WERROR=1`, and `mingw32-make release test WERROR=1`.

### 3. `format` (Clang-Format Style Enforcement)
- Runs `make format-check` on `ubuntu-latest` across all project `.cpp`/`.hpp`/`.h` files (excluding `FORMAT_EXCLUDE`).

---

## Reproducing CI Checks Locally

```bash
make WERROR=1
make test WERROR=1
make release test WERROR=1
make format-check
```
