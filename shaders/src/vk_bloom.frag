//
// Modified by Claude Opus 5.6 on 2026-12-26.
//
#version 450
#include <common.glsl>

// define descriptors
#define DESC_TONE_MAPPING 2

// include descriptors
#include <desc_tone_mapping.glsl>

// include utilities
#include <utils_grayscale.glsl>
#include <utils_tone_mapping.glsl>


layout (set = 0, binding = 0) uniform sampler2D bloom_canvas;
layout (set = 0, binding = 1) uniform sampler2D bloom_blurred;
layout (set = 0, binding = 2) uniform sampler2D light_rays;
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

    vec2 coord = gl_FragCoord.xy / textureSize(bloom_canvas, 0);

    float x = coord.x;
    float y = coord.y;

    if (x < 0 || y < 0){
        discard;
    }

    if (x >= 1 || y >= 1){
        discard;
    }

    color = texture(bloom_canvas, coord);
    vec3 blur = max(saturate_color(texture(bloom_blurred, coord).rgb, bloom_settings.saturation), 0);
    vec3 add = blur - (blur - color.rgb) * bloom_settings.softness;
    color = color + vec4(add * bloom_settings.intensity + texture(light_rays, coord).rgb, 1);
    color.rgb = tone_mapping_apply(color.rgb);

}
