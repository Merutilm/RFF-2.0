//
// Modified by Claude Opus 5.6 on 2026-12-22.
//
#include <common.glsl>
#include <desc_iteration.glsl>

#ifndef UTILS_ITERATION_INCLUDE
#define UTILS_ITERATION_INCLUDE



uint get_iteration_index(ivec2 iter_coord, ivec2 offset) {
    iter_coord.y = int(iteration_info_settings.extent.y) - iter_coord.y - 1;
    iter_coord += offset;
    iter_coord = clamp(iter_coord.xy, ivec2(0), ivec2(iteration_info_settings.extent.xy) - ivec2(1));
    return iter_coord.y * iteration_info_settings.extent.x + iter_coord.x;
}

uint get_iteration_index(ivec2 iter_coord) {
    return get_iteration_index(iter_coord, ivec2(0));
}

double get_log_iteration(ivec2 iter_coord, ivec2 offset){
    return iteration_settings.log_iterations[get_iteration_index(iter_coord, offset)];
}

uint get_modular_index(uint channel, uint index) {
    return channel * iteration_info_settings.extent.x * iteration_info_settings.extent.y + index;
}

double get_modular_length(uint channel) {
    switch (channel) {
        case IMC_PALETTE:
            return iteration_info_settings.palette_length;
        case IMC_STRIPE1:
            return iteration_info_settings.stripe1_length;
        case IMC_STRIPE2:
            return iteration_info_settings.stripe2_length;
        default:
            return iteration_info_settings.slope_length;
    }
}

// the buffer has only one element if the modular iteration is not used, so the length must be checked before accessing.
bool is_modular_available(uint channel) {
    return get_modular_length(channel) > 0;
}

double get_modular_iteration(uint channel, ivec2 iter_coord, ivec2 offset) {
    if (!is_modular_available(channel)) return 0;
    return iteration_modular_settings.iterations[get_modular_index(channel, get_iteration_index(iter_coord, offset))];
}

double get_modular_iteration(uint channel, ivec2 iter_coord) {
    return get_modular_iteration(channel, iter_coord, ivec2(0));
}

// false if the pixel has the default value
bool is_computed(double log_iteration) {
    return log_iteration != -1;
}

bool is_escaped(double log_iteration) {
    return log_iteration > 0 && log_iteration < iteration_info_settings.log_max_value;
}

// exp10 without overflow
double log_to_iteration(double log_iteration) {
    return exp10(min(log_iteration, 300.0lf));
}

// error of the iterations restored from the logarithm
double get_iteration_error(double it_a, double it_b) {
    return max(it_a, it_b) * 1e-12lf;
}

// true if it is possible to determine how many times the difference is wrapped.
bool is_difference_exact(double it_a, double it_b, double len) {
    return get_iteration_error(it_a, it_b) < len * 0.25lf;
}

// a - b, where it_a and it_b are the iterations restored from the logarithm, and mod_a and mod_b are the exact remainder.
// it_a - it_b has no meaning if it is smaller than the error of the logarithm, so the remainder must be used.
double get_iteration_difference(double it_a, double it_b, double mod_a, double mod_b, double len) {
    double coarse = it_a - it_b;
    if (len <= 0) return coarse;

    double wrapped = mod_a - mod_b;
    wrapped -= len * floor(wrapped / len + 0.5lf);

    if (is_difference_exact(it_a, it_b, len)) {
        return wrapped + len * floor((coarse - wrapped) / len + 0.5lf);
    }
    return abs(coarse) > get_iteration_error(it_a, it_b) ? coarse : wrapped;
}

// weights of (0, 0), (1, 0), (0, 1), (1, 1)
double[4] get_interpolation_weights(vec2 rat) {
    return double[4](
    double((1 - rat.x) * rat.y), double(rat.x * rat.y), double((1 - rat.x) * (1 - rat.y)), double(rat.x * (1 - rat.y))
    );
}

// interpolates the remainders, based on the nearest pixel. All arrays must be the same order.
double interpolate_modular(double logs[4], double mods[4], double weights[4], double len) {
    if (len <= 0) return 0;
    int base = -1;
    for (int i = 0; i < 4; ++i) {
        if (is_escaped(logs[i]) && (base == -1 || weights[i] > weights[base])) base = i;
    }
    if (base == -1) return 0;

    double base_iteration = log_to_iteration(logs[base]);
    double result = mods[base];
    for (int i = 0; i < 4; ++i) {
        if (i == base || !is_escaped(logs[i])) continue;
        double iteration = log_to_iteration(logs[i]);
        double difference = get_iteration_difference(iteration, base_iteration, mods[i], mods[base], len);
        // The remainder of a large difference restored from the logarithm has no meaning, and it destroys the exact remainder.
        if (is_difference_exact(iteration, base_iteration, len) || abs(difference) <= len * 0.5lf) {
            result += weights[i] * difference;
        }
    }
    result -= len * floor(result / len);
    return result >= 0 && result < len ? result : 0;
}

double get_log_iteration(ivec2 iter_coord) {
    return iteration_settings.log_iterations[get_iteration_index(iter_coord, ivec2(0))];
}


#endif