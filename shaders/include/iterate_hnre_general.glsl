//
// Created by Claude Opus 5.6 on 2026-12-23.
//
#include <common.glsl>

#ifndef ITERATE_HNRE_GENERAL_INCLUDE
#define ITERATE_HNRE_GENERAL_INCLUDE

// The iteration of the HNRE-General shaders. The number type and all descriptors must be included before this.

// include utilities
#include <utils_hnre.glsl>
#include <utils_mpa.glsl>

// HNRE-General : the level is selected by the distance from the origin, and a row can have multiple chains.

bool is_inside_level(NumComplex z, uint level) {
    return num_lt(norm2(z), num(hnre_meta.levels[level].radius2));
}

// If dz is much smaller than z, the pixel must follow the reference because replacing dz to z loses the digits.
bool can_replace_reference(NumComplex z, NumComplex dz) {
    return !num_lt(max(num_complex_mul(dz, 2)), max(z));
}

NumComplex to_upper_level(NumComplex z, uint level) {
    NumComplex result = num_complex_mul(z, hnre_meta.levels[level].dz_transform);
    num_complex_try_normalize(result);
    return result;
}

NumComplex to_lower_level(NumComplex z, uint level) {
    NumComplex result = num_complex_mul(z, hnre_meta.levels[level - 1].inverse_dz_transform);
    num_complex_try_normalize(result);
    return result;
}

// finds the highest level which can process z
void select_level(inout NumComplex z, inout uint level, bool allow_level_up) {
    bool level_up = allow_level_up;
    while (level_up && level + 1 < hnre_meta.level_count) {
        NumComplex next = to_upper_level(z, level);
        level_up = is_inside_level(next, level + 1);
        if (level_up) {
            z = next;
            ++level;
        }
    }
    while (level > 0 && !is_inside_level(z, level)) {
        z = to_lower_level(z, level);
        --level;
    }
}

// begins the first chain of the level selected by z
void rebase(inout NumBatchStagingData state, NumComplex z, inout uint level, bool allow_level_up) {
    select_level(z, level, allow_level_up);
    state.dz = z;
    // it is squared at the next step, so the mantissa becomes zero if it is rebased many times without this
    num_complex_try_normalize(state.dz);
    state.chain_index = hnre_meta.levels[level].first_reference_chain_index;
    state.ref_iteration = 0;
}

// the next chain can be processed in the other level
void move_to_next_chain(inout NumBatchStagingData state, NumComplex z, inout uint level) {
    num_complex_try_normalize(state.dz);
    // the same row can be repeated in the higher levels, so only the difference of the level is used
    uint next_level = level + hnre_chains.chains[state.chain_index + 1].level_col - hnre_chains.chains[state.chain_index].level_col;
    for (; level < next_level; ++level) {
        state.dz = to_upper_level(state.dz, level);
        z = to_upper_level(z, level);
    }
    for (; level > next_level; --level) {
        state.dz = to_lower_level(state.dz, level);
        z = to_lower_level(z, level);
    }

    if (is_inside_level(z, level) || !can_replace_reference(z, state.dz)) {
        ++state.chain_index;
        state.ref_iteration = 0;
    } else {
        // the reference can be processed in this level, but the pixel cannot
        rebase(state, z, level, false);
    }
}

// the iterations of the previous level are accumulated, and it counts from zero again. dz and chain_index must be updated.
void change_level(uint index, inout NumBatchStagingData state, inout HNRELevel level, uint next_level) {
    state.accumulated_iteration = get_total_iteration(state, level, state.iteration);
    add_raw_iteration(index, state.level, state.iteration);
    if (next_level > state.level) {
        ++state.level_up_count;
    }
    state.level = next_level;
    state.iteration = 0;
    level = hnre_meta.levels[next_level];

    // only the lowest level can escape
    state.distance2 = 0;
    if (next_level == 0) {
        uint orbit_offset = hnre_chains.chains[state.chain_index].orbit_offset;
        state.distance2 = norm2(num_complex_cast(num_complex_add(render_meta.orbit[orbit_offset], state.dz)));
    }

    if (get_remained_iteration(state) == 0 || state.level_up_count >= HNRE_MAX_LEVEL_UP) {
        state.status = HS_MAX_REACHED;
    }
}

// processes a batch of the pixel
void iterate_hnre_general(uvec2 pixel, bool use_mpa) {
    uvec2 extent = iteration_info_settings.extent;
    if (pixel.x >= extent.x || pixel.y >= extent.y) return;

    uint index = pixel.y * extent.x + pixel.x;

    NumBatchStagingData state = batch_data.staging_values[index];
    if (state.status == HS_NOT_STARTED) {
        batch_result_data.completed[index] = CSPR_RUNNING;
        state.level = hnre_meta.level_count - 1;
        state.chain_index = hnre_meta.levels[state.level].first_reference_chain_index;
        state.status = is_inside_real_axis(get_level_dc(hnre_meta.levels[0], pixel)) ? HS_REAL_AXIS : HS_RUNNING;
    }
    if (batch_result_data.completed[index] != CSPR_RUNNING) return;

    HNRELevel level = hnre_meta.levels[state.level];
    HNREChain chain = hnre_chains.chains[state.chain_index];
    NumComplex dc = get_level_dc(level, pixel);
    uint64_t iteration_limit = get_iteration_limit(state, level);

    float bailout2 = render_meta.bailout * render_meta.bailout;
    float prev_distance2 = 0;
    uint batch_iteration = 0;
    uint batch_size = batch_info.batch_size;

    while (state.status == HS_RUNNING && batch_iteration < batch_size)
    {
        NumComplex oldZ2 = num_complex_mul(render_meta.orbit[chain.orbit_offset + compress(state.ref_iteration)], 2);
        NumComplex oldPtbz = num_complex_add(oldZ2, state.dz);

        state.dz = num_complex_add(num_complex_mul(oldPtbz, state.dz), dc);

        ++state.ref_iteration;
        ++state.iteration;
        ++batch_iteration;

        NumComplex z = num_complex_add(render_meta.orbit[chain.orbit_offset + compress(state.ref_iteration)], state.dz);
        bool chain_end = state.ref_iteration == chain.max_ref_iteration;
        bool has_next_chain = state.chain_index + 1 < chain.level_row_end_chain_index;
        bool level_left = false;
        uint next_level = state.level;

        if (state.level == 0) {
            prev_distance2 = state.distance2;
            state.distance2 = norm2(num_complex_cast(z));
        } else {
            level_left = !num_lt(norm2(z), num(level.radius2)) && can_replace_reference(z, state.dz);
        }

        if (state.level == 0 && state.distance2 > bailout2) {
            state.status = HS_ESCAPED;
        } else if (level_left || num_lt(max(z), max(state.dz)) || (chain_end && !has_next_chain)) {
            rebase(state, z, next_level, !level_left);
            chain = hnre_chains.chains[state.chain_index];
        } else if (chain_end) {
            move_to_next_chain(state, z, next_level);
            chain = hnre_chains.chains[state.chain_index];
        } else {
            num_complex_try_normalize(state.dz);

            if (use_mpa && chain.table_size != 0) {
                NumPA pa = lookup(state.ref_iteration, state.dz, chain.table_offset, chain.mapper_offset, UINT64_MAX);
                if (pa.skip > 0) {
                    state.dz = apply(pa, state.dz, dc);
                    state.iteration += pa.skip;
                    state.ref_iteration += pa.skip;
                    ++batch_iteration;
                }
            }
        }

        if (next_level != state.level) {
            change_level(index, state, level, next_level);
            dc = get_level_dc(level, pixel);
            iteration_limit = get_iteration_limit(state, level);
        }

        if (state.status == HS_RUNNING && state.iteration >= iteration_limit) {
            state.status = HS_MAX_REACHED;
        }
    }

    write_result(index, state, level, prev_distance2);
}

#endif
