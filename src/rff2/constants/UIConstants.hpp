//
// Created by Merutilm on 7/14/26.
// Modified by Claude Opus 5.6 on 2026-12-24.
//

#pragma once
#include "imgui.h"

namespace merutilm::rff2::Constants::UI {
    constexpr int LIST_ELEMENTS_PER_PAGE = 100;
    constexpr float UNLIMITED_MAX_DRAG = 1e12f;
    constexpr float UNLIMITED_DRAG_SPEED = 1e8f;
    constexpr float UNLIMITED_MIN_DRAG_ANIM = 0.1f;
    constexpr float UNLIMITED_MIN_DRAG_SCALAR = 0.001f;
    constexpr auto UNLIMITED_FMT_DRAG = "%.3g";


    constexpr float SMOOTH_SCROLL_SENSITIVITY = 150;
    constexpr float SMOOTH_SCROLL_SPEED = 30;

    constexpr int LIST_HEIGHT = 300;
    constexpr auto SELECTED_COLOR_HIGHLIGHT = IM_COL32(255, 255, 0, 255);
    constexpr float SELECTED_COLOR_THICKNESS = 2.0f;
    constexpr float PALETTE_BAR_WIDTH = 160;
    constexpr float PALETTE_REPETITION_DRAG_SPEED = 2.5f; // the whole range is 400 pixels
    constexpr float GRADIENT_BAR_HEIGHT = 48;
    constexpr float GRADIENT_KEY_RADIUS = 6;


    constexpr float CLARITY_MULTIPLIER_UNIT = 0.125f;

    constexpr float DRAG_SPEED_SLOPE = 10;
    constexpr float MIN_DRAG_SLOPE = 1e-9f;
    constexpr float MAX_DRAG_SLOPE = 10000;
    constexpr float STATUS_HEIGHT = 24;
    constexpr auto FMT_SLOPE = "%.3g";

} // namespace merutilm::rff2::Constants::UI
