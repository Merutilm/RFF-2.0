//
// Modified by Claude Opus 5.6 on 2026-12-23.
//
#ifndef DESC_ITERATION_INCLUDE
#define DESC_ITERATION_INCLUDE

#include <enums.glsl>

#ifndef DESC_ITERATION_BUFFER_ACCESS
#define DESC_ITERATION_BUFFER_ACCESS readonly
#endif

// Same as IterationDistribution::MAX_TABLE_SIZE of the CPU
#define PALETTE_RANK_COUNT 259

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
    AutoInterval auto_intervals[IMC_COUNT];
    // 0 if the rank is not used
    uint palette_rank_points;
    // 1 if the values are compared with the modular iteration
    uint palette_rank_modular;
    double palette_rank_cycles;
    // (iteration, rank)
    dvec2 palette_ranks[PALETTE_RANK_COUNT];
} iteration_info_settings;

layout (set = DESC_ITERATION, binding = 1) DESC_ITERATION_BUFFER_ACCESS buffer IterSSBO {
    double log_iterations[];
} iteration_settings;

// [channel * width * height + index]
layout (set = DESC_ITERATION, binding = 2) DESC_ITERATION_BUFFER_ACCESS buffer IterModularSSBO {
    double iterations[];
} iteration_modular_settings;

#endif