//
// Created by Merutilm on 2025-09-03.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once

namespace merutilm::rff2::SharedImageContextIndices {
    static constexpr uint32_t MF_MAIN_RENDER_IMAGE_PRIMARY = 0;
    static constexpr uint32_t MF_MAIN_RENDER_IMAGE_SECONDARY = 1;
    static constexpr uint32_t MF_MAIN_RENDER_IMAGE_DEPTH = 2;
    static constexpr uint32_t MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_PRIMARY = 3;
    static constexpr uint32_t MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_SECONDARY = 4;
    static constexpr uint32_t MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_LIGHT_RAYS = 5;

    // not multiframe
    static constexpr uint32_t MAIN_RENDER_IMAGE_SNAPSHOT = 0;
}
