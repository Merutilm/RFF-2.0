//
// Modified by Claude Opus 5.6 on 2026-12-26.
//
#ifndef DESC_STRIPE_INCLUDE
#define DESC_STRIPE_INCLUDE


layout (set = DESC_STRIPE, binding = 0) uniform StripeUBO {
    uint type;
    float first_interval;
    float second_interval;
    float opacity;
    float offset;
    float animation_speed;
    uint coloring;
    float line_width;
} stripe_settings;

#endif