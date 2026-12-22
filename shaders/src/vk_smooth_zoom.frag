//
// Modified by Claude Opus 5.6 on 2026-12-22.
//
#version 450
#include <common.glsl>

// define descriptors
#define DESC_SMOOTH_ZOOM 1
#define DESC_ITERATION 2

// include descriptors
#include <desc_smooth_zoom.glsl>
#include <desc_iteration.glsl>

// include utilities
#include <utils_iteration.glsl>


layout(set = 0, binding = 0) uniform sampler2D canvas;
layout(set = 0, binding = 1) uniform sampler2D snapshot;


layout(location = 0) in vec3 fragColor;
layout(location = 1) in vec2 fragTexcoord;

layout(location = 0) out vec4 color;

void main() {

    vec2 coord = gl_FragCoord.xy / iteration_info_settings.extent;

    float zoom_delta = pow(10, float(smooth_zoom_settings.log_zoom_delta));

    coord = (coord - 0.5f) / zoom_delta - smooth_zoom_settings.pos_delta + 0.5f;

    // the previous image is shown until the pixel is computed
    if (is_computed(get_log_iteration(ivec2(floor(coord * iteration_info_settings.extent))))) {
        color = texture(canvas, coord);
    } else {
        color = texture(snapshot, coord);
    }
}
