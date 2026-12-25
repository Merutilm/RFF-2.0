//
// Created by Claude Opus 5.6 on 2026-12-23.
//
#include <common.glsl>

#ifndef ITERATE_INCLUDE
#define ITERATE_INCLUDE

// The iteration of the shaders without HNRE. The number type and all descriptors must be included before this.

// include utilities
#include <utils_perturbation.glsl>
#include <utils_interior.glsl>
#include <utils_mpa.glsl>

// processes a batch of the pixel
void iterate(uvec2 pixel, bool use_mpa) {
    uvec2 extent = iteration_info_settings.extent;
    if (pixel.x >= extent.x || pixel.y >= extent.y) return;

    uint index = pixel.y * extent.x + pixel.x;
    NumBatchStagingData state = batch_data.staging_values[index];
    if (state.iteration == 0) batch_result_data.completed[index] = CSPR_RUNNING;
    if (batch_result_data.completed[index] != CSPR_RUNNING) return;

    NumComplex dc = num_complex_add(num_complex(offset_conversion(pixel, extent)), render_meta.offset);

    if (state.iteration == 0 && is_inside_real_axis(dc)) {
        iteration_settings.log_iterations[index] = render_meta.log_max_iteration;
        batch_result_data.completed[index] = CSPR_REAL_AXIS;
        return;
    }

    float bailout2 = render_meta.bailout * render_meta.bailout;
    float prev_distance2 = 0;
    uint batch_iteration = 0;
    uint batch_size = batch_info.batch_size;
    uint64_t max_iteration = uint64_t(exp10(render_meta.log_max_iteration));

    while (state.iteration < max_iteration && batch_iteration < batch_size)
    {
        if (use_mpa && mp_table_info.len != 0) {
            NumPA pa = lookup(state.ref_iteration, state.dz, 0, 0, UINT64_MAX);
            if (pa.skip > 0) {
                state.dz = apply(pa, state.dz, dc);
                state.iteration += pa.skip;
                state.ref_iteration += pa.skip;
                ++batch_iteration;

                if (state.iteration >= max_iteration) {
                    break;
                }
            }
        }

        if (state.ref_iteration != render_meta.max_ref_iteration) {
            NumComplex oldZ2 = num_complex_mul(render_meta.orbit[compress(state.ref_iteration)], 2);
            NumComplex oldPtbz = num_complex_add(oldZ2, state.dz);

            state.dz = num_complex_add(num_complex_mul(oldPtbz, state.dz), dc);

            ++state.ref_iteration;
            ++state.iteration;
            ++batch_iteration;
        }

        NumComplex z = num_complex_add(render_meta.orbit[compress(state.ref_iteration)], state.dz);
        prev_distance2 = state.distance2;
        state.distance2 = norm2(num_complex_cast(z));

        if (state.ref_iteration == render_meta.max_ref_iteration || num_lt(max(z), max(state.dz))) {
            state.ref_iteration = 0;
            state.dz = z;
        }

        num_complex_try_normalize(state.dz);

        if (state.distance2 > bailout2) {
            float ratio = get_exterior_double_value_iteration_ratio(sqrt(prev_distance2), sqrt(state.distance2));
            iteration_settings.log_iterations[index] = log10(double(state.iteration) + ratio);
            batch_result_data.completed[index] = CSPR_COMPLETED;
            return;
        }
    }

    if (state.iteration >= max_iteration) {
        iteration_settings.log_iterations[index] = render_meta.log_max_iteration;
        batch_result_data.completed[index] = CSPR_COMPLETED;
        return;
    }

    iteration_settings.log_iterations[index] = log10(double(state.iteration));
    batch_data.staging_values[index] = state;
}

#endif
