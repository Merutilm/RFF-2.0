//
// Created by Claude Opus 5.6 on 2026-12-23.
//
#include <mpa.glsl>
#include <utils_complex.glsl>
#include <utils_fex.glsl>

#ifndef NUM_INCLUDE
#define NUM_INCLUDE

// The number type of the reference, MPA and pixels. Include one of num_float.glsl or num_fex.glsl.

#define NumComplex vec2
#define NumPA PA
#define NumBatchStagingData BatchStagingData

float num(float a) {
    return a;
}

NumComplex num_complex(vec2 a) {
    return a;
}

NumComplex num_complex(FexComplex a) {
    return fex_complex_cast(a);
}

NumComplex num_complex_add(NumComplex a, NumComplex b) {
    return a + b;
}

NumComplex num_complex_mul(NumComplex a, NumComplex b) {
    return complex_mul(a, b);
}

NumComplex num_complex_mul(NumComplex a, float b) {
    return a * b;
}

void num_complex_try_normalize(inout NumComplex a) {
    // noop
}

vec2 num_complex_cast(NumComplex a) {
    return a;
}

float num_complex_re(NumComplex a) {
    return a.x;
}

bool num_complex_is_real(NumComplex a) {
    return a.y == 0;
}

bool num_lt(float a, float b) {
    return a < b;
}

#endif
