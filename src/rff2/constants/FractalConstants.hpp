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
    constexpr size_t MAX_PALETTE_LEVELS = 8;
    // the levels and their powers
    constexpr size_t MAX_PALETTE_LAYERS = 32; // Same as PALETTE_LAYER_COUNT of the shader
    // The ratio of the longest period to the shortest period which is displayed by the pixel. The shorter one is found from
    // the remainder of the longest one, so it must be precise enough. It is also the maximum multiplier, so two adjacent
    // layers can always be displayed together.
    constexpr uint32_t MAX_PALETTE_PERIOD_RANGE = 10000000; // Same as PALETTE_PERIOD_RANGE of the shader
    // The center weight of the palette is 1 within this times the longer side, and it is proportional to the distance from
    // the center outside. The edge is still proportional after it is zoomed out 2 times, so it must not exceed 1/4
    constexpr float PALETTE_CENTER_RADIUS = 0.25f; // Same as PALETTE_CENTER_RADIUS of the shader
    // How many times the period of the palette is repeated in the height of the image. See ShdPaletteSettings
    constexpr float MIN_PALETTE_REPETITION = 0.1f;
    constexpr float MAX_PALETTE_REPETITION = 1000;
    // the end must be greater than the beginning, because the result of smoothstep() is undefined if they are the same
    constexpr float MIN_PALETTE_REPETITION_RATIO = 1.1f;
    // Power Count is initialized to the largest one which does not exceed this
    constexpr uint32_t DEFAULT_PALETTE_POWER_RANGE = 1000000;
    // the lower levels are not visible at all if the level is opaque
    constexpr float DEFAULT_PALETTE_OPACITY = 0.5f;
    // the product of this and the 64-bit iteration is representable
    constexpr double MAX_MODULAR_LENGTH = 1e288;
    constexpr size_t MAX_GRADIENT_KEYS = 64;
    constexpr size_t GRADIENT_COLORS = 2048;
    // the lowest and the highest pixels are ignored to find how many times the palette is repeated in the image
    constexpr double PALETTE_FADE_TRIM_RATIO = 0.1;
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
    // The highest level of the loop is the last one whose radius of the view does not exceed this. The smaller one is
    // faster, but the image is wrong.
    constexpr double HNRE_LOOP_LOG_MAX_RADIUS = -2;
    // The levels of the loop are omitted if their iterations are smaller than the whole iteration by this many digits
    constexpr double HNRE_LOOP_LOG_PRECISION = 16;
    // the maximum |z| at the end of the captured reference, to be considered as the nucleus.
    // The result of the locator has the error of about 1e-3 if the period is short
    constexpr double HNRE_LOOP_MAX_NUCLEUS_OFFSET = 1e-2;
} // namespace merutilm::rff2::Constants::Fractal
