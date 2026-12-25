//
// Modified by Claude Opus 5.6 on 2026-12-24.
//
#ifndef DESC_PALETTE_INCLUDE
#define DESC_PALETTE_INCLUDE

#include <desc_iteration.glsl>

// Same as ShdPaletteLayer of the CPU
struct PaletteLayer {
    uint level;
    uint color_offset;
    uint color_count;
    float opacity;
    float animation_ratio;
    // log10 of the period
    float log_period;
    // how many times the period of the next layer is longer than this
    uint next_multiplier;
    // the position of the first iteration by the offset of the level
    float level_offset;
    // how many times it is longer than the shortest period
    double period;
    // the position of the first iteration by the offset of the whole palette
    double shift;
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
    // 1 if the modular iteration has the position in the periods which are picked for each pixel
    uint picked_by_pixel;
    // 1 if the first layer is repeated after the last one
    uint looped;
    // log10 of how many times the period is repeated in the height of the image. The longer period appears in the range of
    // visible, and it hides the shorter ones in the range of hidden
    float log_visible_begin;
    float log_visible_end;
    float log_hidden_begin;
    float log_hidden_end;
    PaletteLayer layers[PALETTE_LAYER_COUNT];
    vec4 interior;
    vec4 palette[];
} palette_settings;

#endif
