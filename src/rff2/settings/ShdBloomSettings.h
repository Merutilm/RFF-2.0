//
// Created by Merutilm on 2025-05-04.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once

namespace merutilm::rff2 {
    struct ShdBloomSettings {
        float threshold;
        float radius;
        float softness;
        float intensity;
        float saturation = 0; // only for the blurred light
    };
}