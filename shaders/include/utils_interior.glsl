//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#ifndef UTILS_INTERIOR_INCLUDE
#define UTILS_INTERIOR_INCLUDE

// The interior detection without iterations. The number type and all descriptors must be included before this.

// Every point of the real axis between -2 and 0.25 is in the Mandelbrot set, so no iterations are required.
// Same as MB2Perturbator::isInsideRealAxis()
bool is_inside_real_axis(NumComplex dc) {
    // the first segment always starts from the lowest level, so its z_1 is c
    NumComplex c = num_complex_add(render_meta.orbit[1], dc);

    // -2 and 0.25 are excluded, because the values outside of the set can be rounded to them
    return num_complex_is_real(c) && num_lt(num(-2), num_complex_re(c)) && num_lt(num_complex_re(c), num(0.25));
}

#endif
