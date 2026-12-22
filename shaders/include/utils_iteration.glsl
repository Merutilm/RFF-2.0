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

bool is_escaped(double log_iteration) {
    return log_iteration > 0 && log_iteration < iteration_info_settings.log_max_value;
}

// exp10 without overflow
double log_to_iteration(double log_iteration) {
    return exp10(min(log_iteration, 300.0lf));
}

// a - b, where it_a and it_b are the iterations restored from the logarithm, and mod_a and mod_b are the exact remainder.
// it_a - it_b has no meaning if it is smaller than the error of the logarithm, so the remainder must be used.
double get_iteration_difference(double it_a, double it_b, double mod_a, double mod_b, double len) {
    double coarse = it_a - it_b;
    if (len <= 0) return coarse;

    double wrapped = mod_a - mod_b;
    wrapped -= len * floor(wrapped / len + 0.5lf);

    double error = max(it_a, it_b) * 1e-12lf;
    if (error < len * 0.25lf) {
        // it is possible to determine how many times it is wrapped.
        return wrapped + len * floor((coarse - wrapped) / len + 0.5lf);
    }
    return abs(coarse) > error ? coarse : wrapped;
}

// weights of (0, 0), (1, 0), (0, 1), (1, 1)
double[4] get_interpolation_weights(vec2 rat) {
    return double[4](
    double((1 - rat.x) * rat.y), double(rat.x * rat.y), double((1 - rat.x) * (1 - rat.y)), double(rat.x * (1 - rat.y))
    );
}

// interpolates the remainders. All arrays must be the same order.
double interpolate_modular(double logs[4], double mods[4], double weights[4], double len) {
    if (len <= 0) return 0;
    int base = -1;
    double base_iteration = 0;
    double result = 0;
    for (int i = 0; i < 4; ++i) {
        if (!is_escaped(logs[i])) continue;
        double iteration = log_to_iteration(logs[i]);
        if (base == -1) {
            base = i;
            base_iteration = iteration;
            result = mods[i];
            continue;
        }
        result += weights[i] * get_iteration_difference(iteration, base_iteration, mods[i], mods[base], len);
    }
    result = mod(result, len);
    return result < len ? result : 0;
}

double get_modular_iteration_interpolated(uint channel, vec2 iter_coord) {
    double len = get_modular_length(channel);
    if (len <= 0) return 0;

    // the weights must be the same as get_iteration_interpolated()
    ivec2 it = ivec2(iter_coord);
    vec2 itd = fract(iter_coord);
    const ivec2 offsets[4] = ivec2[4](ivec2(0, 0), ivec2(1, 0), ivec2(0, 1), ivec2(1, 1));
    double logs[4];
    double mods[4];
    for (int i = 0; i < 4; ++i) {
        logs[i] = get_log_iteration(it, offsets[i]);
        mods[i] = get_modular_iteration(channel, it, offsets[i]);
    }
    return interpolate_modular(logs, mods, get_interpolation_weights(itd), len);
}

double get_iteration_interpolated(vec2 iter_coord) {
    ivec2 it = ivec2(iter_coord);
    vec2 itd = fract(iter_coord);
    double it_max = iteration_info_settings.log_max_value;
    double it00 = get_log_iteration(it, ivec2(0, 0));
    double it01 = get_log_iteration(it, ivec2(0, 1));
    double it10 = get_log_iteration(it, ivec2(1, 0));
    double it11 = get_log_iteration(it, ivec2(1, 1));

    it00 = it_max <= it00 ? it_max * 2 : it00;
    it01 = it_max <= it01 ? it_max * 2 : it01;
    it10 = it_max <= it10 ? it_max * 2 : it10;
    it11 = it_max <= it11 ? it_max * 2 : it11;

    double it0 = it00 * (1 - itd.x) + it10 * itd.x;
    double it1 = it01 * (1 - itd.x) + it11 * itd.x;
    return min(it_max, it0 * itd.y + it1 * (1 - itd.y));
}

double get_log_iteration(ivec2 iter_coord) {
    return iteration_settings.log_iterations[get_iteration_index(iter_coord, ivec2(0))];
}


#endif