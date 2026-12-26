//
// Modified by Claude Opus 5.6 on 2026-12-26.
//
#pragma once
#include "ShdAutoIntervalSettings.h"
#include "ShdStripeType.h"
#include "ShdIterationColoringMethod.hpp"

namespace merutilm::rff2 {
    struct ShdStripeSettings {
        ShdStripeType stripeType;
        float firstInterval;
        float secondInterval;
        float opacity;
        float offset;
        float animationSpeed;
        ShdIterationColoringMethod iterationColoring;

        ShdAutoIntervalSettings autoInterval = {}; // replaces firstInterval and secondInterval
        // how many times the stripes are repeated from the minimum to the maximum
        double firstIntervalCycles = 5;
        double secondIntervalCycles = 1;

        float lineWidth = 1.5f; // in pixels, only for ShdStripeType::CONTOUR
    };
}