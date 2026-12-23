//
// Created by Merutilm on 2025-05-08.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <cstdint>

namespace merutilm::rff2 {
    struct VidAnimationSettings {
        float overZoom;
        bool showText;
        float mps;
        uint32_t paletteSmoothing = 4; // number of keyframes to replace the ranks of the palette
    };
}
