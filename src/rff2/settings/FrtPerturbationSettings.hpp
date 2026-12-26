//
// Created by Merutilm on 2026-05-13.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <cstdint>
#include "../calc/iteration_types.hpp"

namespace merutilm::rff2 {
    struct FrtPerturbationSettings {
        double logMaxIteration;
        bool smoothIteration;
        bool autoMaxIteration;
        uint8_t interiorDetectRadiusPower;
        uint16_t autoIterationMultiplier;
        bool absoluteIterationMode;
    };
}