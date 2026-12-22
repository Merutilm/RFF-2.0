//
// Modified by Claude Opus 5.6 on 2026-12-22.
//
#ifndef DESC_ITERATION_INCLUDE
#define DESC_ITERATION_INCLUDE

#ifndef DESC_ITERATION_BUFFER_ACCESS
#define DESC_ITERATION_BUFFER_ACCESS readonly
#endif

layout (set = DESC_ITERATION, binding = 0) uniform IterUBO {
    uvec2 extent;
    double log_max_value;
    // 0 if the modular iteration is unavailable
    double palette_length;
    double stripe1_length;
    double stripe2_length;
    double slope_length;
} iteration_info_settings;

layout (set = DESC_ITERATION, binding = 1) DESC_ITERATION_BUFFER_ACCESS buffer IterSSBO {
    double log_iterations[];
} iteration_settings;

// [channel * width * height + index]
layout (set = DESC_ITERATION, binding = 2) DESC_ITERATION_BUFFER_ACCESS buffer IterModularSSBO {
    double iterations[];
} iteration_modular_settings;

#endif