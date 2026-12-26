//
// Created by Claude Opus 5.6 on 2026-12-26.
//
#ifndef DESC_EDGE_GLOW_INCLUDE
#define DESC_EDGE_GLOW_INCLUDE

layout (set = DESC_EDGE_GLOW, binding = 0) uniform EdgeGlowUBO {
    float strength;
    float depth;
    float sharpness;
    vec3 color;
} edge_glow_settings;

#endif
