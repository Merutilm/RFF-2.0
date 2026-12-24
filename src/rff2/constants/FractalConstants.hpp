//
// Created by Merutilm on 2025-08-09.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <cstdint>
#include <memory>

namespace merutilm::rff2::Constants::Fractal {
    constexpr uint32_t HOTPATH_INTERRUPT_CHECK_INTERVAL = 1024;
    constexpr double ZOOM_MIN = 1.0;
    constexpr double ZOOM_INTERVAL = 0.235;
    constexpr double COMPUTESHADER_ZOOM_THRESHOLD = 35;
    constexpr double MULTITHREAD_ZOOM_THRESHOLD = 300;
    constexpr uint16_t GAUSSIAN_MAX_WIDTH = 200;
    constexpr double MAX_LOC_LEN = 5;
    constexpr int64_t EXP10_ADDITION = 15;
    constexpr float BAILOUT_THRESHOLD_ITERATION_SMOOTHING_METHOD = 64;
    constexpr size_t MAX_PALETTE_LEN = 1000000;
    constexpr double DEFAULT_MIN_LOG_INTERVAL = 0;
    // the product of the modular length and the 64-bit iteration must be representable
    constexpr double MAX_LOG_INTERVAL = 280;
    constexpr double MIN_AUTO_INTERVAL_CYCLES = 0.01;
    constexpr double MAX_AUTO_INTERVAL_CYCLES = 1000000;
    // greater than 1, because the iteration can be less than the first color while interpolating two maps
    constexpr double AUTO_INTERVAL_MODULAR_MULTIPLIER = 4;
    constexpr float DEFAULT_PALETTE_TRIM_RATIO = 0.1f;
    constexpr float MAX_PALETTE_TRIM_RATIO = 0.49f;
    constexpr uint32_t MAX_PALETTE_SMOOTHING = 64;
    constexpr double HNRE_MIN_PERIOD_MULTIPLIER = 1000;
    // the rolled back point is searched again if it is farther than this from the escaped point
    constexpr uint32_t HNRE_MAX_ROLLBACK_ITERATION = 16;
    constexpr uint32_t HNRE_MAX_LOCATE_ATTEMPTS = 3;
    constexpr uint8_t HNRE_INTERFERENCE_TOLERANCE_POWER = 2;
    constexpr double HNRE_MAX_W4_LOG_RADIUS = -4;
    // The radius of the view in the coordinates where the captured Minibrot is normalized, its own radius is about 2.
    // The approximation of the captured period is not valid if the view is much larger than that.
    constexpr double HNRE_MAX_DC_RADIUS = 10;
    // |z| of the higher levels can be larger than the root of the maximum double, so |z|^2 is limited to avoid overflow
    constexpr double HNRE_MAX_DISTANCE = 1e150;
    constexpr double HNRE_MAX_LEVEL_RADIUS2 = 1e290; // must be smaller than HNRE_MAX_DISTANCE^2
} // namespace merutilm::rff2::Constants::Fractal
