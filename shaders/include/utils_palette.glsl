//
// Modified by Claude Opus 5.6 on 2026-12-22.
//
#include <desc_time.glsl>
#include <desc_iteration.glsl>
#include <desc_palette.glsl>
#include <enums.glsl>

#ifndef UTILS_PALETTE_INCLUDE
#define UTILS_PALETTE_INCLUDE

// modular_iteration : the remainder of the iteration divided by palette_length. Single coloring method is already applied.
vec4 palette_get_color(double log_iteration, double modular_iteration) {

    if (log_iteration == 0 || log_iteration >= iteration_info_settings.log_max_value) {
        return palette_settings.interior;
    }

    bool use_modular = palette_settings.coloring == ICM_LINEAR && iteration_info_settings.palette_length > 0
    && iteration_info_settings.palette_length == double(palette_settings.interval);

    double iteration;
    switch (palette_settings.coloring) {
        case ICM_LINEAR:
            iteration = use_modular ? modular_iteration : exp10(log_iteration);
            break;
        case ICM_SQUARE_ROOT:
            iteration = sqrt(exp10(log_iteration));
            break;
        case ICM_LOG:
            iteration = log_iteration;
            break;
    }

    switch (use_modular ? SICM_NORMAL : palette_settings.single_coloring) {
        case SICM_NONE:
            iteration = iteration - mod(iteration, 1);
            break;
        case SICM_NORMAL:
            break;
        case SICM_REVERSED:
            iteration = iteration + 1 - 2 * mod(iteration, 1);
            break;
    }

    double timed_offset_ratio = palette_settings.offset - double(time_settings.time * palette_settings.animation_speed / palette_settings.interval);
    double palette_offset_ratio = mod(iteration / double(palette_settings.interval) + timed_offset_ratio, 1);
    double palette_offset = palette_offset_ratio * double(palette_settings.size);
    float palette_offset_decimal = float(mod(palette_offset, 1));

    uint cpl = uint(palette_offset_ratio * palette_settings.size);
    uint npl = (cpl + 1) % palette_settings.size;

    vec4 cc = palette_settings.palette[cpl];
    vec4 nc = palette_settings.palette[npl];

    return cc * (1 - palette_offset_decimal) + nc * (palette_offset_decimal);
}

#endif