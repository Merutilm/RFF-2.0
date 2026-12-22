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

// modular1, modular2 : the remainder of the iteration divided by stripe1_length and stripe2_length
float stripe_get_multiplier(double iteration, double modular1, double modular2, bool allow_modular){

    if(stripe_settings.type == ST_NONE) return 1;

    bool use_modular = allow_modular && stripe_settings.coloring == ICM_LINEAR && is_escaped(iteration)
    && iteration_info_settings.stripe1_length > 0
    && iteration_info_settings.stripe1_length == double(stripe_settings.first_interval)
    && iteration_info_settings.stripe2_length == double(stripe_settings.second_interval);

    switch (stripe_settings.coloring) {
        case ICM_LINEAR:
            iteration = exp10(iteration);
            break;
        case ICM_SQUARE_ROOT:
            iteration = sqrt(exp10(iteration));
            break;
        case ICM_LOG:
            break;
    }

    double offset = stripe_settings.offset + stripe_settings.animation_speed * time_settings.time;
    double iter_curr1 = (use_modular ? modular1 : iteration) - offset;
    double iter_curr2 = (use_modular ? modular2 : iteration) - offset;
    float black;
    float rat1 = float(mod(iter_curr1, stripe_settings.first_interval)) / stripe_settings.first_interval;
    float rat2 = float(mod(iter_curr2, stripe_settings.second_interval)) / stripe_settings.second_interval;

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