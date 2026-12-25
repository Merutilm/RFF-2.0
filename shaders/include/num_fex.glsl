//
// Created by Claude Opus 5.6 on 2026-12-23.
//
#include <mpa.glsl>
#include <utils_complex.glsl>
#include <utils_fex.glsl>

#ifndef NUM_INCLUDE
#define NUM_INCLUDE

// The number type of the reference, MPA and pixels. Include one of num_float.glsl or num_fex.glsl.

#define NumComplex FexComplex
#define NumPA FexPA
#define NumBatchStagingData FexBatchStagingData

Fex num(float a) {
    return fex(a);
}

NumComplex num_complex(vec2 a) {
    return fex_complex(a);
}

NumComplex num_complex(FexComplex a) {
    return a;
}

NumComplex num_complex_add(NumComplex a, NumComplex b) {
    return fex_complex_add(a, b);
}

NumComplex num_complex_mul(NumComplex a, NumComplex b) {
    return fex_complex_mul(a, b);
}

NumComplex num_complex_mul(NumComplex a, float b) {
    return fex_complex_mul(a, fex(b));
}

void num_complex_try_normalize(inout NumComplex a) {
    fex_complex_try_normalize(a);
}

vec2 num_complex_cast(NumComplex a) {
    return fex_complex_cast(a);
}

Fex num_complex_re(NumComplex a) {
    return a.re;
}

bool num_complex_is_real(NumComplex a) {
    return a.im.mantissa == 0;
}

bool num_lt(Fex a, Fex b) {
    return fex_lt(a, b);
}

#endif
