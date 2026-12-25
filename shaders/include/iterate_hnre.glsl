//
// Created by Claude Opus 5.6 on 2026-12-23.
//
#include <common.glsl>

#ifndef ITERATE_HNRE_INCLUDE
#define ITERATE_HNRE_INCLUDE

// The iteration of the HNRE-Special shaders. The number type and all descriptors must be included before this.

// include utilities
#include <utils_hnre.glsl>
#include <utils_mpa.glsl>

// HNRE-Special : the pixel starts from the highest level, and the level only goes down.

// the points to roll back are initialized to the current point
void reset_candidate(inout NumBatchStagingData state) {
    state.candidate_z = state.dz;
    state.candidate_iteration = state.iteration;
    state.rebased_dz = state.dz;
    state.rebased_iteration = state.iteration;
    state.search_end = 0;
}

// rolls back to the last point which is close to the origin, and goes to the lower level
void go_down(uint index, inout NumBatchStagingData state, inout HNRELevel level) {
    add_raw_iteration(index, state.level, state.candidate_iteration);
    state.accumulated_iteration = get_total_iteration(state, level, state.candidate_iteration);
    --state.level;
    level = hnre_meta.levels[state.level];
    state.dz = num_complex_mul(state.candidate_z, level.inverse_dz_transform);
    num_complex_try_normalize(state.dz);
    state.distance2 = norm2(num_complex_cast(state.dz));
    state.iteration = 0;
    state.ref_iteration = 0;
    reset_candidate(state);

    if (get_remained_iteration(state) == 0) {
        state.status = HS_MAX_REACHED;
    }
}

// processes a batch of the pixel
void iterate_hnre(uvec2 pixel, bool use_mpa) {
    uvec2 extent = iteration_info_settings.extent;
    if (pixel.x >= extent.x || pixel.y >= extent.y) return;

    uint index = pixel.y * extent.x + pixel.x;

    NumBatchStagingData state = batch_data.staging_values[index];
    if (state.status == HS_NOT_STARTED) {
        batch_result_data.completed[index] = CSPR_RUNNING;
        state.level = hnre_meta.level_count - 1;
        state.status = is_inside_real_axis(get_level_dc(hnre_meta.levels[0], pixel)) ? HS_REAL_AXIS : HS_RUNNING;
    }
    if (batch_result_data.completed[index] != CSPR_RUNNING) return;

    HNRELevel level = hnre_meta.levels[state.level];
    HNREChain chain = hnre_chains.chains[level.first_reference_chain_index];
    NumComplex dc = get_level_dc(level, pixel);
    uint64_t iteration_limit = get_iteration_limit(state, level);

    float bailout2 = render_meta.bailout * render_meta.bailout;
    float prev_distance2 = 0;
    uint batch_iteration = 0;
    uint batch_size = batch_info.batch_size;

    while (state.status == HS_RUNNING && batch_iteration < batch_size)
    {
        bool use_mpa = use_mpa && chain.table_size != 0;

        NumComplex oldZ2 = num_complex_mul(render_meta.orbit[chain.orbit_offset + compress(state.ref_iteration)], 2);
        NumComplex oldPtbz = num_complex_add(oldZ2, state.dz);

        state.dz = num_complex_add(num_complex_mul(oldPtbz, state.dz), dc);

        ++state.ref_iteration;
        ++state.iteration;
        ++batch_iteration;

        NumComplex z = num_complex_add(render_meta.orbit[chain.orbit_offset + compress(state.ref_iteration)], state.dz);
        prev_distance2 = state.distance2;
        state.distance2 = norm2(num_complex_cast(z));

        if (state.distance2 <= bailout2) {
            if (state.ref_iteration == chain.max_ref_iteration || num_lt(max(z), max(state.dz))) {
                state.ref_iteration = 0;
                state.dz = z;
                state.rebased_dz = z;
                state.rebased_iteration = state.iteration;
                state.search_end = 0;
            }

            num_complex_try_normalize(state.dz);

            if (state.distance2 < hnre_meta.radius_threshold && state.iteration >= state.candidate_iteration) {
                state.candidate_z = z;
                state.candidate_iteration = state.iteration;
            }

            if (use_mpa) {
                // use shorter skips as it gets closer to the escaped point
                uint64_t max_skip = state.search_end > state.ref_iteration
                ? (state.search_end - state.ref_iteration) / 2 : UINT64_MAX;
                NumPA pa = lookup(state.ref_iteration, state.dz, chain.table_offset, chain.mapper_offset, max_skip);
                if (pa.skip > 0) {
                    state.dz = apply(pa, state.dz, dc);
                    state.iteration += pa.skip;
                    state.ref_iteration += pa.skip;
                    ++batch_iteration;
                }
            }

            if (state.iteration >= iteration_limit) {
                state.status = HS_MAX_REACHED;
            }
        } else if (state.level == 0) {
            state.status = HS_ESCAPED;
        } else if (use_mpa && state.search_end == 0
                   && state.iteration > state.candidate_iteration + HNRE_MAX_ROLLBACK_ITERATION) {
            // the point to roll back can be skipped by MPA, iterate again from the last rebased point
            state.search_end = uint(state.ref_iteration);
            state.dz = state.rebased_dz;
            state.iteration = state.rebased_iteration;
            state.ref_iteration = 0;
            state.distance2 = 0;
        } else {
            go_down(index, state, level);
            chain = hnre_chains.chains[level.first_reference_chain_index];
            dc = get_level_dc(level, pixel);
            iteration_limit = get_iteration_limit(state, level);
        }
    }

    write_result(index, state, level, prev_distance2);
}

#endif
