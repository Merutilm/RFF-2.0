//
// Created by Merutilm on 2025-05-04.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <cstdint>
namespace merutilm::rff2 {
    struct VidExportSettings {
        float fps;
        uint16_t quality; // constant quality of NVENC, 1 ~ 51. The smaller one is better
    };
}
