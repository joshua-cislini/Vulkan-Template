// =============================================================================
//  triangle.frag — Fragment Shader (GLSL 450 -> compiled to SPIR-V by glslc)
// =============================================================================
//  Runs once per covered pixel (fragment) inside the rasterized triangle.
//  See vulkan-tutorial.com: "Drawing a triangle -> Graphics pipeline -> Shader modules"
// =============================================================================
#version 450

// Interpolated color received from triangle.vert (`layout(location = 0) out`).
layout(location = 0) in vec3 fragColor;

// Final output color written to color attachment 0 of our VkRenderPass
// (referenced by `VkAttachmentReference::attachment = 0`).
layout(location = 0) out vec4 outColor;

// Push constant block updated directly in the command buffer via vkCmdPushConstants().
// Push constants are the fastest way to pass small per-frame or per-draw data
// (< 128 bytes guaranteed on all Vulkan GPUs) without allocating a UBO.
layout(push_constant) uniform PushConstants {
	float time;
} pc;

// [Next Step — vulkan-tutorial.com: "Texture mapping -> Combined image sampler"]
// To sample a texture in this shader, declare a descriptor binding:
//   layout(binding = 1) uniform sampler2D texSampler;
// and sample it with `texture(texSampler, fragTexCoord)`.

void main() {
	// Gently pulse the RGB channels over time using 120-degree phase-shifted
	// sine waves (0, 2*pi/3, 4*pi/3 radians) so the triangle stays lively.
	// Because the swap chain uses VK_FORMAT_B8G8R8A8_SRGB, the GPU converts
	// this linear color value into perceptual sRGB automatically on output.
	vec3 animatedColor =
		fragColor * (0.6 + 0.4 * sin(pc.time * 2.0 + vec3(0.0, 2.094, 4.188)));
	outColor = vec4(animatedColor, 1.0);
}
