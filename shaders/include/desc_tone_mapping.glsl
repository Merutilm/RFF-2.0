//
// Created by Claude Opus 5.6 on 2026-12-26.
//
#ifndef DESC_TONE_MAPPING_INCLUDE
#define DESC_TONE_MAPPING_INCLUDE

layout (set = DESC_TONE_MAPPING, binding = 0) uniform ToneMappingUBO {
    float knee;
} tone_mapping_settings;

#endif
