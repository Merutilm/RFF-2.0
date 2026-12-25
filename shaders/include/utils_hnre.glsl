//
// Created by Claude Opus 5.6 on 2026-12-23.
//
#include <common.glsl>
#include <math_constants.glsl>

#ifndef UTILS_HNRE_INCLUDE
#define UTILS_HNRE_INCLUDE

// Shared by HNRE-Special and HNRE-General. The number type and all descriptors must be included before this.

#include <utils_perturbation.glsl>
#include <utils_interior.glsl>
#include <utils_dex.glsl>

NumComplex get_level_dc(HNRELevel level, uvec2 pixel) {
    vec2 offset = vec2(pixel) - vec2(iteration_info_settings.extent) / 2;
    NumComplex dc = num_complex_add(num_complex_mul(level.dc_scale, num_complex(offset)), level.dc_offset);
    num_complex_try_normalize(dc);
    return dc;
}

// iterations of the lowest level to reach the max iteration, 0 : already reached
uint64_t get_remained_iteration(NumBatchStagingData state) {
    return dex_cast_uint(dex_add(hnre_meta.max_iteration, dex_neg(state.accumulated_iteration)));
}

// the last iteration of the current level
uint64_t get_iteration_limit(NumBatchStagingData state, HNRELevel level) {
    return state.level == 0 ? get_remained_iteration(state) : level.max_iteration;
}

Dex get_total_iteration(NumBatchStagingData state, HNRELevel level, uint64_t level_iteration) {
    return dex_add(state.accumulated_iteration, dex_mul(dex(double(level_iteration)), dex_normalize(level.step_period)));
}

bool is_raw_iteration_available() {
    return hnre_raw_iterations.values.length() > 0;
}

void set_raw_iteration(uint index, uint level, uint64_t level_iteration) {
    if (!is_raw_iteration_available()) return;
    hnre_raw_iterations.values[hnre_meta.level_count * index + level] = level_iteration;
}

void add_raw_iteration(uint index, uint level, uint64_t level_iteration) {
    if (!is_raw_iteration_available()) return;
    hnre_raw_iterations.values[hnre_meta.level_count * index + level] += level_iteration;
}

void set_raw_decimal(uint index, double decimal) {
    if (!is_raw_iteration_available()) return;
    uvec2 extent = iteration_info_settings.extent;
    hnre_raw_iterations.values[hnre_meta.level_count * extent.x * extent.y + index] = doubleBitsToUint64(decimal);
}

// stores the state of the pixel, and writes the result
void write_result(uint index, NumBatchStagingData state, HNRELevel level, float prev_distance2) {
    batch_data.staging_values[index] = state;

    if (state.status == HS_MAX_REACHED || state.status == HS_REAL_AXIS) {
        iteration_settings.log_iterations[index] = render_meta.log_max_iteration;
        set_raw_iteration(index, 0, UINT64_MAX);
        batch_result_data.completed[index] = state.status == HS_REAL_AXIS ? CSPR_REAL_AXIS : CSPR_COMPLETED;
        return;
    }

    Dex total_iteration = get_total_iteration(state, level, state.iteration);

    if (state.status == HS_ESCAPED) {
        float ratio = get_exterior_double_value_iteration_ratio(sqrt(prev_distance2), sqrt(state.distance2));
        iteration_settings.log_iterations[index] = dex_log10(dex_add(total_iteration, dex(double(ratio))));
        add_raw_iteration(index, state.level, state.iteration);
        set_raw_decimal(index, double(ratio));
        batch_result_data.completed[index] = CSPR_COMPLETED;
        return;
    }

    // not completed, it can be zero if the pixel is rolled back to the beginning
    iteration_settings.log_iterations[index] = dex_log10(dex_add(total_iteration, dex(1)));
}

#endif
