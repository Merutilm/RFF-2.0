//
// Modified by Claude Opus 5.6 on 2026-12-26.
//
#pragma once
#include <glm/glm.hpp>
#include "ShdAutoIntervalSettings.h"

namespace merutilm::rff2 {
    struct ShdSurfaceSettings {
        float depth;
        float shadowBrightness;
        float shadowOpacity;

        float lightZenith;
        float lightAzimuth;
        float lightSharpness;
        float lightStrength;

        float distortionStrength;
        float reflectionRatio;
        float refractionRatio;

        float waveFrequency;
        glm::vec2 waveOffset;
        float waveSpeed;
        float waveStrength;

        ShdAutoIntervalSettings autoInterval = {}; // divides the difference of the iterations, before multiplying depth

        // the colors of the thin film, like the soap bubble
        float iridescenceStrength = 0;
        float iridescenceThickness = 400; // in nanometers
        float iridescenceVariation = 0.5f; // how much the thickness depends on the direction of the slope

        float metallicStrength = 0;
        float metallicRoughness = 0.3f;
    };
}
