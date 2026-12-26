//
// Modified by Claude Opus 5.6 on 2026-12-26.
//
#ifndef DESC_ITERATION_INCLUDE
#define DESC_ITERATION_INCLUDE

#include <enums.glsl>

#ifndef DESC_ITERATION_BUFFER_ACCESS
#define DESC_ITERATION_BUFFER_ACCESS readonly
#endif

// Same as IterationDistribution::MAX_TABLE_SIZE of the CPU
#define PALETTE_RANK_COUNT 259
// Same as MAX_PALETTE_LAYERS of the CPU
#define PALETTE_LAYER_COUNT 32
// Same as MAX_PALETTE_PERIOD_RANGE of the CPU
#define PALETTE_PERIOD_RANGE 10000000

struct AutoInterval {
    // 0 if the automatic interval is not used
    double len;
    double log_start;
    // the minimum double if it is unavailable
    double modular_start;
    double phase;
};

layout (set = DESC_ITERATION, binding = 0) uniform IterUBO {
    uvec2 extent;
    double log_max_value;
    // 0 if the modular iteration is unavailable
    double palette_length;
    double stripe1_length;
    double stripe2_length;
    double slope_length;
    AutoInterval auto_intervals[IMC_VIDEO_COUNT];
    // 0 if the rank is not used
    uint palette_rank_points;
    // 1 if the values are compared with the modular iteration
    uint palette_rank_modular;
    double palette_rank_cycles;
    // the color is mixed with the color of the next palette. 0 if it is not used
    double next_palette_ratio;
    uint next_palette_rank_points;
    // (iteration, rank), the next palette starts from PALETTE_RANK_COUNT
    dvec2 palette_ranks[2 * PALETTE_RANK_COUNT];
    // the strengths of the layers, 4 layers for each vector. The next palette starts from PALETTE_LAYER_COUNT / 4
    vec4 palette_strengths[2 * PALETTE_LAYER_COUNT / 4];
    // log10 of the unit of the gradients, 0 if no levels are omitted by the HNRE loop
    double log_unit;
    // the picked periods are counted from the end of these loops of the palette
    double palette_skipped_loops;
    // the automatic interval of the edge glow, 0 if it is not used
    double edge_glow_length;
} iteration_info_settings;

layout (set = DESC_ITERATION, binding = 1) DESC_ITERATION_BUFFER_ACCESS buffer IterSSBO {
    double log_iterations[];
} iteration_settings;

// [channel * width * height + index]
layout (set = DESC_ITERATION, binding = 2) DESC_ITERATION_BUFFER_ACCESS buffer IterModularSSBO {
    double iterations[];
} iteration_modular_settings;

#endif