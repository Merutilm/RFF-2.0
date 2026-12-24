//
// Modified by Claude Opus 5.6 on 2026-12-24.
//
#ifndef DESC_PALETTE_INCLUDE
#define DESC_PALETTE_INCLUDE

#include <desc_iteration.glsl>

// Same as ShdPaletteLayer of the CPU
struct PaletteLayer {
    uint level;
    // the layers of the same group share the modular iteration
    uint group;
    uint color_offset;
    uint color_count;
    float opacity;
    float animation_ratio;
    // log10 of the period
    float log_period;
    // 1 if it is generated to fill the gap of the periods, and its opacity is 0
    uint intermediate;
    // how many times it is longer than the shortest period
    double period;
    double offset;
    // the modular length of the group, if the manual interval is used
    double group_length;
    // (r, g, b) is weighted by the alpha, and the last element is the average of the alpha
    vec4 average_color;
};

layout (set = DESC_PALETTE, binding = 0) buffer PaletteSSBO {
    // from the shortest period
    uint layer_count;
    // of the shortest period
    float interval;
    uint coloring;
    uint single_coloring;
    float animation_speed;
    // 1 if the strength of the layers is determined by the gradient of each pixel
    uint faded_by_pixel;
    PaletteLayer layers[PALETTE_LAYER_COUNT];
    vec4 interior;
    vec4 palette[];
} palette_settings;

#endif
