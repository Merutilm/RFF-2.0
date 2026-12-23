//
// Modified by Claude Opus 5.6 on 2026-12-23.
//
#include <mpa.glsl>

#ifndef DESC_RENDER_META_INCLUDE
#define DESC_RENDER_META_INCLUDE

#extension GL_EXT_shader_explicit_arithmetic_types_int64: require

struct BatchStagingData {
    uint64_t iteration;
    uint64_t ref_iteration;
    vec2 dz;
    float distance2;
#ifdef HNRE_BATCH_STAGING_DATA_FIELDS
    HNRE_BATCH_STAGING_DATA_FIELDS
#endif
};


layout (std430, set = DESC_RENDER_META, binding = 0) readonly buffer RenderMeta {
    double log_max_iteration;
    uint64_t max_ref_iteration;
    float log_zoom;
    float bailout;
    float clarity_multiplier;
    uint smooth_iteration;
    vec2 offset;
    vec2 orbit[];
} render_meta;

layout (set = DESC_RENDER_META, binding = 1) uniform MPTableInfo {
    uint64_t len;
} mp_table_info;

layout (std430, set = DESC_RENDER_META, binding = 2) readonly buffer MPTableData {
    PA[] table;
} mp_table_data;

layout (std430, set = DESC_RENDER_META, binding = 3) readonly buffer MPMapperMeta {
    MPIndexMapper[] mapper;
} mp_mapper_meta;


layout (set = DESC_RENDER_META, binding = 4) uniform BatchInfo{
    uint batch_size;
} batch_info;

layout (std430, set = DESC_RENDER_META, binding = 5) buffer BatchData{
    BatchStagingData[] staging_values;
} batch_data;

#endif