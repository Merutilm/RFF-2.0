//
// Modified by Claude Opus 5.6 on 2026-12-26.
//
#include <common.glsl>
#include <desc_iteration.glsl>
#include <desc_stripe.glsl>
#include <desc_time.glsl>
#include <utils_iteration.glsl>

#ifndef UTILS_STRIPE_INCLUDE
#define UTILS_STRIPE_INCLUDE

// modular : the remainder of the iteration divided by the modular length of the channel
// returns the position in the single stripe, 0 to 1
float stripe_get_ratio(uint channel, double log_iteration, double modular, float interval, bool allow_modular) {
    bool use_modular = allow_modular && is_escaped(log_iteration) && is_modular_matched(channel, stripe_settings.coloring, interval);
    double iteration = use_modular ? modular : convert_iteration(log_iteration, stripe_settings.coloring);
    double offset = stripe_settings.offset + stripe_settings.animation_speed * time_settings.time;

    if (is_auto_interval_used(channel)) {
        double start = get_auto_start(channel, stripe_settings.coloring, use_modular);
        double difference = get_auto_difference(channel, iteration, start, use_modular) - offset;
        AutoInterval auto_interval = iteration_info_settings.auto_intervals[channel];
        return float(mod(difference / auto_interval.len + auto_interval.phase, 1));
    }
    return float(mod(iteration - offset, interval)) / interval;
}

bool stripe_is_gradient_used() {
    return stripe_settings.type == ST_CONTOUR;
}

// how dark the thin band is. center : the position of the band, 0 to 1
float stripe_get_pulse(float ratio, float center) {
    float distance = (ratio - center) / 0.08;
    return exp(-distance * distance);
}

// How many times the interval is repeated in the single pixel.
// gradient : see get_encoded_gradient()
float stripe_get_pixel_rate(uint channel, double log_iteration, vec2 gradient, float interval) {
    if (!is_gradient_computed(gradient)) return 0;

    // The interval is converted to the unit of the iteration, n. The derivatives of sqrt(n) and log10(n) are used.
    double len = is_auto_interval_used(channel) ? iteration_info_settings.auto_intervals[channel].len : double(interval);
    double log_len = log10(len);
    switch (stripe_settings.coloring) {
        case ICM_SQUARE_ROOT:
            log_len += log_iteration * 0.5lf + log10(2.0lf);
            break;
        case ICM_LOG:
            log_len += log_iteration + log10(LN10);
            break;
    }

    // the sum of the gradient is 8 times of the difference of the adjacent pixels
    const float MAX_RATE = 1e6;
    float log_divisor = float(log_len - iteration_info_settings.log_unit);
    vec2 rate = vec2(exp10_difference(abs(gradient.x), log_divisor), exp10_difference(abs(gradient.y), log_divisor)) / 8;
    return length(min(rate, vec2(MAX_RATE)));
}

// The line which has the constant width in the screen, at the beginning of each interval.
// line_width : in pixels of the map
float stripe_get_contour(float ratio, float pixel_rate, float line_width) {
    const float MAX_DENSITY = 0.5;
    const float MIN_RATE = 1e-12;// avoids the division by 0 if the pixel is flat
    float density = line_width * pixel_rate;
    float distance = min(ratio, 1 - ratio) / max(pixel_rate, MIN_RATE);
    float line = clamp(line_width * 0.5 + 0.5 - distance, 0, 1) * min(line_width, 1);

    // the lines are not distinguishable if the interval is too short, so it is replaced with the uniform color
    return mix(line, min(density, MAX_DENSITY), smoothstep(MAX_DENSITY * 0.6, MAX_DENSITY * 1.6, density));
}

// modular1, modular2 : the remainder of the iteration divided by stripe1_length and stripe2_length
// gradient : used only if stripe_is_gradient_used(), see get_encoded_gradient()
// scale : how much the map is magnified
float stripe_get_multiplier(double iteration, double modular1, double modular2, bool allow_modular, vec2 gradient, float scale){

    if(stripe_settings.type == ST_NONE) return 1;

    float rat1 = stripe_get_ratio(IMC_STRIPE1, iteration, modular1, stripe_settings.first_interval, allow_modular);
    float rat2 = stripe_get_ratio(IMC_STRIPE2, iteration, modular2, stripe_settings.second_interval, allow_modular);
    float black;

    switch (stripe_settings.type) {
        case ST_SINGLE_DIRECTION: {
                                   black = rat1 * rat2;
                                   break;
                               }
        case ST_SMOOTH: {
                                   black = pow((sin(rat1 * DOUBLE_PI) + 1) * (sin(rat2 * DOUBLE_PI) + 1) / 4, 2);
                                   break;
                               }
        case ST_SMOOTH_SQUARED: {
                                   black = pow((sin(rat1 * DOUBLE_PI) + 1) * (sin(rat2 * DOUBLE_PI) + 1) / 4, 4);
                                   break;
                               }
        case ST_TRIANGLE: {
                                   black = (1 - abs(2 * rat1 - 1)) * (1 - abs(2 * rat2 - 1));
                                   break;
                               }
        case ST_PULSE: {
                                   black = max(0.5 * stripe_get_pulse(rat1, 0.5), stripe_get_pulse(rat2, 0.5));
                                   break;
                               }
        case ST_DOUBLE: {
                                   float pulse1 = max(stripe_get_pulse(rat1, 0.4), stripe_get_pulse(rat1, 0.6));
                                   float pulse2 = max(stripe_get_pulse(rat2, 0.4), stripe_get_pulse(rat2, 0.6));
                                   black = max(0.5 * pulse1, pulse2);
                                   break;
                               }
        case ST_CONTOUR: {
                                   if (!is_escaped(iteration)) return 1;
                                   float line_width = stripe_settings.line_width * float(iteration_info_settings.extent.x) / 1280.0 / scale;
                                   float rate1 = stripe_get_pixel_rate(IMC_STRIPE1, iteration, gradient, stripe_settings.first_interval);
                                   float rate2 = stripe_get_pixel_rate(IMC_STRIPE2, iteration, gradient, stripe_settings.second_interval);
                                   // the second line is thicker, like the index contour of the map
                                   black = max(stripe_get_contour(rat1, rate1, line_width), stripe_get_contour(rat2, rate2, line_width * 2));
                                   break;
                               }
    }
    return 1 - black * stripe_settings.opacity;
}

float stripe_get_multiplier(double iteration, double modular1, double modular2, vec2 gradient, float scale){
    return stripe_get_multiplier(iteration, modular1, modular2, true, gradient, scale);
}

float stripe_get_multiplier(double iteration){
    return stripe_get_multiplier(iteration, 0, 0, false, vec2(GRADIENT_NOT_COMPUTED), 1);
}

#endif