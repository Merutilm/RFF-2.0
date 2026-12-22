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
    constexpr double SLOPE_MODULAR_LEN = 1048576; // must be greater than the actual iteration difference of adjacent pixels
    constexpr double HNRE_MIN_PERIOD_MULTIPLIER = 1000;
    // the rolled back point is searched again if it is farther than this from the escaped point
    constexpr uint32_t HNRE_MAX_ROLLBACK_ITERATION = 16;
    constexpr uint32_t HNRE_MAX_LOCATE_ATTEMPTS = 3;
    constexpr uint8_t HNRE_INTERFERENCE_TOLERANCE_POWER = 2;
    constexpr double HNRE_MAX_W4_LOG_RADIUS = -4;
} // namespace merutilm::rff2::Constants::Fractal
