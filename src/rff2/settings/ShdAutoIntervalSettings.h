//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include "../constants/FractalConstants.hpp"

namespace merutilm::rff2 {
    /** The difference between the minimum and the maximum iteration of the image is used as the interval. */
    struct ShdAutoIntervalSettings {
        bool use = false;
        double minLogInterval = Constants::Fractal::DEFAULT_MIN_LOG_INTERVAL;
        double maxLogInterval = Constants::Fractal::MAX_LOG_INTERVAL;
    };
} // namespace merutilm::rff2
