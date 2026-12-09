# `shaders/` — Vulkan GLSL & SPIR-V Shaders

This directory contains GLSL shader source files for the Vulkan rendering and compute pipelines.

---

## Automatic Shader Compilation

The `Makefile` recursively discovers all shaders in `shaders/` and compiles them to SPIR-V bytecode using Google's `glslc` compiler:

| Stage | Extension | Output Path |
|---|---|---|
| **Vertex** | `.vert` | `build/<mode>/bin/shaders/<name>.vert.spv` |
| **Fragment** | `.frag` | `build/<mode>/bin/shaders/<name>.frag.spv` |
| **Compute** | `.comp` | `build/<mode>/bin/shaders/<name>.comp.spv` |
| **Geometry** | `.geom` | `build/<mode>/bin/shaders/<name>.geom.spv` |
| **Tessellation** | `.tesc`, `.tese` | `build/<mode>/bin/shaders/<name>.tes*.spv` |
| **Mesh / Task** | `.mesh`, `.task` | `build/<mode>/bin/shaders/<name>.mesh.spv` |
| **Ray Tracing** | `.rgen`, `.rmiss`, `.rchit`, `.rahit`, `.rint`, `.rcall` | `build/<mode>/bin/shaders/<name>.r*.spv` |

---

## Features

1. **Mode-Aware Shader Flags (`config.mk`)**:
   - **Debug (`BUILD=debug`)**: Passes `DEBUG_SHADER_FLAGS ?= -g` so RenderDoc and other GPU debuggers show original GLSL lines.
   - **Release (`BUILD=release`)**: Passes `RELEASE_SHADER_FLAGS ?= -O` to optimize SPIR-V bytecode.
2. **Automatic `#include` Dependency Tracking**:
   - Every shader is compiled with `-MD -MF build/<mode>/obj/shaders/<name>.d`, so editing a shared `.glsl` include file automatically triggers recompilation of every shader that includes it.
3. **Standalone Target**:
   - Run `make shaders` anytime to recompile shaders independently of C++ code.
4. **Validated Loading**:
   - `readSpirvFile()` in `src/vulkan_utils.cpp` reads `.spv` binaries directly into 4-byte-aligned `std::vector<uint32_t>` and verifies `SPIRV_MAGIC_NUMBER` (`0x07230203`).

---

## Starter Shaders

- **[`triangle.vert`](triangle.vert)**: Generates the RGB triangle bufferlessly from `gl_VertexIndex` in Vulkan NDC (`Y` down, `Z` in `[0, 1]`). Includes commented `[Next Step]` examples for vertex buffer attributes (`inPosition`) and Uniform Buffer Objects (`mat4 model/view/proj`).
- **[`triangle.frag`](triangle.frag)**: Receives interpolated `fragColor` and animates brightness smoothly using `layout(push_constant)` elapsed time (`pc.time`).
