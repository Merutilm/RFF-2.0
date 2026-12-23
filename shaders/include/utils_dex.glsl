//
// Created by Claude Opus 5.6 on 2026-12-23.
//
#include <dex.glsl>
#include <math.glsl>

#ifndef UTILS_DEX_INCLUDE
#define UTILS_DEX_INCLUDE

// It is slow, do not use this in the hot loop.

#define DEX_MANTISSA_BIT_COUNT 52
#define DEX_MAX_UINT_EXPONENT 62

// 2^exponent, -1022 <= exponent <= 1023
double dex_exp2(int exponent) {
    return packDouble2x32(uvec2(0u, uint(exponent + 1023) << 20u));
}

Dex dex_normalize(Dex a) {
    if (a.mantissa == 0) return Dex(0, 0);
    uvec2 b = unpackDouble2x32(a.mantissa);
    int e = int((b.y >> 20u) & 0x7FFu) - 1022;
    return Dex(a.exponent + e, packDouble2x32(uvec2(b.x, (b.y & 0x800FFFFFu) | 0x3FE00000u)));
}

Dex dex(double a) {
    return dex_normalize(Dex(0, a));
}

Dex dex_neg(Dex a) {
    return Dex(a.exponent, -a.mantissa);
}

// a and b must be normalized
Dex dex_add(Dex a, Dex b) {
    if (a.mantissa == 0) return b;
    if (b.mantissa == 0) return a;
    if (a.exponent < b.exponent) {
        Dex temp = a;
        a = b;
        b = temp;
    }
    int64_t shift = a.exponent - b.exponent;
    if (shift > DEX_MANTISSA_BIT_COUNT + 1) return a;
    return dex_normalize(Dex(a.exponent, a.mantissa + b.mantissa * dex_exp2(-int(shift))));
}

Dex dex_mul(Dex a, Dex b) {
    return dex_normalize(Dex(a.exponent + b.exponent, a.mantissa * b.mantissa));
}

// 0 if it is negative, the maximum is 2^DEX_MAX_UINT_EXPONENT. a must be normalized
uint64_t dex_cast_uint(Dex a) {
    if (a.mantissa <= 0 || a.exponent <= 0) return 0;
    if (a.exponent > DEX_MAX_UINT_EXPONENT) return uint64_t(1) << DEX_MAX_UINT_EXPONENT;
    return uint64_t(a.mantissa * dex_exp2(int(a.exponent)));
}

double dex_log10(Dex a) {
    return log10(a.mantissa) + double(a.exponent) * D_LOG10_2;
}

#endif
