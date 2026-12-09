// =============================================================================
//  triangle.vert — Vertex Shader (GLSL 450 -> compiled to SPIR-V by glslc)
// =============================================================================
//  How this integrates with the template:
//    - The Makefile detects every shader in `shaders/` and compiles it via
//      `glslc` into `build/<mode>/bin/shaders/triangle.vert.spv`.
//    - Debug builds pass `-g` to glslc (source-level shader debugging in
//      RenderDoc); release builds pass `-O` (optimized SPIR-V).
//    - `#include` directives inside shaders are tracked automatically (-MD -MF).
//
//  See vulkan-tutorial.com: "Drawing a triangle -> Graphics pipeline -> Shader modules"
// =============================================================================
#version 450

// Output attribute sent from the vertex stage to the fragment stage.
// Must match `layout(location = 0) in vec3 fragColor;` in triangle.frag.
// The rasterizer automatically barycentrically interpolates this across pixels.
layout(location = 0) out vec3 fragColor;

// [Next Step — vulkan-tutorial.com: "Vertex buffers" & "Uniform buffers"]
// When switching from hardcoded vertices to a vertex buffer + MVP matrix:
//   layout(location = 0) in vec3 inPosition;
//   layout(location = 1) in vec3 inColor;
//   layout(binding = 0) uniform UniformBufferObject {
//       mat4 model;
//       mat4 view;
//       mat4 proj;
//   } ubo;

// Bufferless vertex positions in Vulkan Normalized Device Coordinates (NDC):
//   X: [-1.0, +1.0] (left to right)
//   Y: [-1.0, +1.0] (top to bottom — NOTE: Y is inverted compared to OpenGL!)
//   Z: [ 0.0, +1.0] (near plane to far plane — [0, 1] instead of OpenGL's [-1, 1])
const vec2 positions[3] = vec2[](
	vec2(0.0, -0.5),  // Top vertex (negative Y is near the top of the screen)
	vec2(0.5, 0.5),   // Bottom-right vertex (clockwise order matches frontFace)
	vec2(-0.5, 0.5)   // Bottom-left vertex
);

// Per-vertex sRGB colors: Red, Green, Blue.
const vec3 colors[3] = vec3[](
	vec3(1.0, 0.0, 0.0), // Top: Red
	vec3(0.0, 1.0, 0.0), // Bottom-right: Green
	vec3(0.0, 0.0, 1.0)  // Bottom-left: Blue
);

void main() {
	// `gl_VertexIndex` is a built-in GLSL input driven by `vkCmdDraw(..., 3, ...)`.
	// `gl_Position` is the required clip-space output (x, y, z, w).
	gl_Position = vec4(positions[gl_VertexIndex], 0.0, 1.0);
	fragColor = colors[gl_VertexIndex];
}
