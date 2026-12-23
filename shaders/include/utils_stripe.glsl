//
// Modified by Claude Opus 5.6 on 2026-12-22.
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

// modular1, modular2 : the remainder of the iteration divided by stripe1_length and stripe2_length
float stripe_get_multiplier(double iteration, double modular1, double modular2, bool allow_modular){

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
    }
    return 1 - black * stripe_settings.opacity;
}

float stripe_get_multiplier(double iteration, double modular1, double modular2){
    return stripe_get_multiplier(iteration, modular1, modular2, true);
}

float stripe_get_multiplier(double iteration){
    return stripe_get_multiplier(iteration, 0, 0, false);
}

#endif