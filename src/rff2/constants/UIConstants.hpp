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

    // settings panel
    constexpr float RAIL_WIDTH = 76;
    constexpr float RAIL_ITEM_HEIGHT = 62;
    constexpr float DEFAULT_PAGE_WIDTH = 460;
    constexpr float MIN_PAGE_WIDTH = 380;
    constexpr float MAX_PAGE_WIDTH = 760;
    constexpr float SPLITTER_WIDTH = 6;
    constexpr float LABEL_WIDTH_RATIO = 0.43f; // the ratio to the width of the row
    constexpr float CHANGED_MARK_WIDTH = 16;
    constexpr float SWITCH_WIDTH_RATIO = 1.6f; // the ratio to the height
    constexpr float HELP_WIDTH_RATIO = 28; // the ratio to the font size
    constexpr float SMALL_FONT_SIZE = 15;
    constexpr float TITLE_FONT_SIZE = 26;
    constexpr int PRESET_PREVIEW_COLORS = 32;
    constexpr float PRESET_PREVIEW_WIDTH = 128;

    constexpr float ANIMATION_SECONDS = 0.2f;
    constexpr float SLIDE_SECONDS = 0.25f;
    constexpr float PAGE_APPEARANCE_OFFSET = 14; // the page moves up while it appears

    constexpr auto RAIL_COLOR = IM_COL32(11, 13, 17, 255);
    constexpr auto CARD_COLOR = IM_COL32(24, 27, 34, 255);
    constexpr auto ACCENT_COLOR = IM_COL32(66, 133, 244, 255);
    constexpr auto ACCENT_WEAK_COLOR = IM_COL32(66, 133, 244, 46);
    constexpr auto HOVERED_COLOR = IM_COL32(255, 255, 255, 18);
    constexpr auto CHANGED_MARK_COLOR = IM_COL32(255, 176, 60, 255);
    constexpr auto SWITCH_OFF_COLOR = IM_COL32(62, 67, 78, 255);
    constexpr auto CANCEL_COLOR = IM_COL32(176, 58, 58, 255);

} // namespace merutilm::rff2::Constants::UI
