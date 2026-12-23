//
// Created by Claude Opus 5.6 on 2026-12-23.
//
#include <mpa.glsl>
#include <math_constants.glsl>

#ifndef UTILS_MPA_INCLUDE
#define UTILS_MPA_INCLUDE

// num_float.glsl or num_fex.glsl must be included before this.

NumPA invalid_sentinel() {
    NumPA pa;
    pa.skip = 0;
    return pa;
}

bool is_valid(NumPA pa, NumComplex dz) {
    return num_lt(max(dz), pa.radius);
}

// table_offset, mapper_offset : the beginning of the table of the current reference
// max_skip : the longer approximations are not used
NumPA lookup(uint64_t ref_iteration, NumComplex dz, uint table_offset, uint mapper_offset, uint64_t max_skip) {
    if (ref_iteration == 0) {
        return invalid_sentinel();
    }

    MPIndexMapper mapper = mp_mapper_meta.mapper[mapper_offset + uint(ref_iteration)];

    if (mapper.mapped == UINT64_MAX) {
        return invalid_sentinel();
    }

    uint mapped = table_offset + uint(mapper.mapped);

    NumPA pa = mp_table_data.table[mapped];

    if (pa.skip > max_skip || !is_valid(pa, dz)) {
        return invalid_sentinel();
    }

    for (uint j = uint(mapper.levels); j > 1; --j) {
        NumPA test = mp_table_data.table[mapped + j - 1];

        if (test.skip <= max_skip && is_valid(test, dz)) {
            return test;
        }
    }

    return pa;
}

NumComplex apply(NumPA pa, NumComplex dz, NumComplex dc) {
    return num_complex_add(num_complex_mul(pa.an, dz), num_complex_mul(pa.bn, dc));
}

#endif
