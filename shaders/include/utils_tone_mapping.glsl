//
// Created by Claude Opus 5.6 on 2026-12-26.
//
#include <desc_tone_mapping.glsl>

#ifndef UTILS_TONE_MAPPING_INCLUDE
#define UTILS_TONE_MAPPING_INCLUDE

// Compresses the color brighter than the knee to less than 1. All components are multiplied by the same value, so the
// hue is preserved.
vec3 tone_mapping_apply(vec3 color) {
    float knee = tone_mapping_settings.knee;
    float high = max(max(color.r, color.g), color.b);
    if (knee >= 1 || high <= knee) return color;

    float range = 1 - knee;
    float compressed = knee + range * (1 - exp((knee - high) / range));
    return color * compressed / high;
}

#endif
