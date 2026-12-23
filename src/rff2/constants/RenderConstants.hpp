//
// Created by Merutilm on 7/26/26.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once

namespace merutilm::rff2::Constants::Render {
    constexpr uint32_t MIN_WINDOW_WIDTH = 100;
    constexpr uint32_t MIN_WINDOW_HEIGHT = 100;

    constexpr uint32_t INIT_WINDOW_WIDTH = 1280;
    constexpr uint32_t INIT_WINDOW_HEIGHT = 720;

    constexpr float MIN_CLARITY_MULTIPLIER = 0.125;
    constexpr float MAX_CLARITY_MULTIPLIER = 4;

    constexpr float MIN_FPS = 30;
    constexpr float INIT_FPS = 100;
    constexpr float MAX_FPS = 240;

    constexpr uint32_t COMPUTE_SHADER_INIT_BATCH_SIZE = 16;
    /** |z|^2 of the next step must be representable as float, to compare it with the radius of the level. */
    constexpr double COMPUTE_SHADER_MAX_LEVEL_RADIUS2 = 1e36;
}