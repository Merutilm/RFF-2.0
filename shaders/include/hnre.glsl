//
// Created by Claude Opus 5.6 on 2026-12-23.
//
#include <dex.glsl>
#include <common.glsl>

#ifndef HNRE_INCLUDE
#define HNRE_INCLUDE

#extension GL_EXT_shader_explicit_arithmetic_types_int64: require

// num_float.glsl or num_fex.glsl must be included before this.
// It must be included before the descriptor of the render meta, because it extends BatchStagingData.

// the rolled back point is searched again if it is farther than this from the escaped point
#define HNRE_MAX_ROLLBACK_ITERATION 16
// the pixel is considered as max reached if the level goes up more than this
#define HNRE_MAX_LEVEL_UP 65536

// The fields appended to BatchStagingData. "iteration" is the iterations of the current level.
// accumulated_iteration : iterations before entering the current level
#ifdef HNRE_GENERAL
// chain_index : the index of the current reference
// level_up_count : how many times the level went up
#define HNRE_BATCH_STAGING_DATA_FIELDS \
    Dex accumulated_iteration; \
    uint chain_index; \
    uint level_up_count; \
    uint level; \
    uint status;
#else
// candidate_z : the last point which is close to the origin, the pixel is rolled back to this point when it escapes
// rebased_dz : the last rebased point, the search begins from this point
// search_end : the reference iteration of the escaped point, 0 : not searching
#define HNRE_BATCH_STAGING_DATA_FIELDS \
    Dex accumulated_iteration; \
    NumComplex candidate_z; \
    uint64_t candidate_iteration; \
    NumComplex rebased_dz; \
    uint64_t rebased_iteration; \
    uint search_end; \
    uint level; \
    uint status;
#endif

struct HNRELevel {
    // pixel offset -> dc of this level
    NumComplex dc_scale;
    NumComplex dc_offset;
    // z of the upper level -> z of this level
    NumComplex inverse_dz_transform;
    // z of this level -> z of the upper level
    NumComplex dz_transform;
    Dex step_period;
    uint64_t max_iteration;
    // z is processed in the lower level if |z|^2 is not smaller than this
    float radius2;
    // the chain to begin when the pixel is rebased or enters this level
    uint first_reference_chain_index;
};

struct HNREChain {
    uint max_ref_iteration;
    uint orbit_offset;
    uint table_offset;
    uint mapper_offset;
    // 0 : MPA is not used
    uint table_size;
    // the level where the chain is processed
    uint level_col;
    // the index next to the last chain of the level row
    uint level_row_end_chain_index;
};

#endif
