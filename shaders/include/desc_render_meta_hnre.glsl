//
// Created by Claude Opus 5.6 on 2026-12-23.
//
#include <hnre.glsl>

#ifndef DESC_RENDER_META_HNRE_INCLUDE
#define DESC_RENDER_META_HNRE_INCLUDE

layout (std430, set = DESC_RENDER_META, binding = 6) readonly buffer HNREMeta {
    Dex max_iteration;
    float radius_threshold;
    uint level_count;
    HNRELevel levels[];
} hnre_meta;

layout (std430, set = DESC_RENDER_META, binding = 7) readonly buffer HNRESegments {
    HNRESegment segments[];
} hnre_segments;

// The iterations of each level, the length is 0 if it is not required.
// [level_count * index + level] : iterations, [level_count * width * height + index] : bits of the decimal part
layout (std430, set = DESC_RENDER_META, binding = 8) buffer HNRERawIterations {
    uint64_t values[];
} hnre_raw_iterations;

#endif
