//
// Modified by Claude Opus 5.6 on 2026-12-22.
//
#version 450
#include <common.glsl>

// define descriptors
#define DESC_ITERATION 0
#define DESC_PALETTE 1
#define DESC_TIME 2
#define DESC_BATCH_RESULT 3
#define DESC_SMOOTH_ZOOM 4

// include descriptors
#include <desc_iteration.glsl>
#include <desc_palette.glsl>
#include <desc_time.glsl>
#include <desc_batch_result.glsl>
#include <desc_smooth_zoom.glsl>

// include utilities
#include <utils_iteration.glsl>
#include <utils_palette.glsl>

layout (set = 5, binding = 0) uniform sampler2D snapshot;

layout (location = 0) in vec3 fragColor;
layout (location = 1) in vec2 fragTexcoord;

layout (location = 0) out vec4 color;
layout (constant_id = 0) const uint perturbation_main_iterator = 0;

void main() {

    ivec2 iter_coord = ivec2(gl_FragCoord.xy);
    double iteration = get_log_iteration(iter_coord);

    if (!is_computed(iteration)) {
        // It is replaced again after the post-processing. This prevents the empty pixels from being blurred.
        color = texelFetch(snapshot, iter_coord, 0);
        return;
    }

    if (iteration == 0) {;
        color = vec4(0, 0, 0, 1);
        return;
    }

    color = palette_get_color(iteration, get_modular_iteration(IMC_PALETTE, iter_coord));

    uint index = (iteration_info_settings.extent.y - iter_coord.y - 1) * iteration_info_settings.extent.x + iter_coord.x;
    if(smooth_zoom_settings.pos_delta == vec2(0) && smooth_zoom_settings.log_zoom_delta == 0 && perturbation_main_iterator == PMI_GPU && batch_result_data.completed[index] == CSPR_RUNNING){
        color.rgb *= 0.2;
    }

}