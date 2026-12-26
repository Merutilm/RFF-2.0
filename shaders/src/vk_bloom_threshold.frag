//
// Modified by Claude Opus 5.6 on 2026-12-26.
//
#version 450
#include <common.glsl>

// define descriptors

// include descriptors

// include utilities
#include <utils_grayscale.glsl>



layout (input_attachment_index = 0, set = 0, binding = 0) uniform subpassInput canvas;

layout (set = 1, binding = 0) uniform BloomUBO {
    float threshold;
    float radius;
    float softness;
    float intensity;
    float saturation;
} bloom_settings;

layout (location = 0) in vec3 fragColor;
layout (location = 1) in vec2 fragTexcoord;
layout (location = 0) out vec4 color;

void main() {
    vec4 c = subpassLoad(canvas);
    if (grayscale(c.rgb) < bloom_settings.threshold) {
        color = vec4(0, 0, 0, 1);
        return;
    }
    color = c;
}