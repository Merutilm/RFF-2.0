//
// Created by Merutilm on 10/14/26.
//

#pragma once
#include <array>
#include <cstdint>

#include "SIMDChunkInfo.hpp"

namespace merutilm::rff2 {

    struct SIMDChunk {
        size_t threadId = 0;
        uint32_t validLen = 0;
        uint32_t xRes = 1;
        uint32_t yRes = 1;
        std::array<SIMDChunkInfo, RFF_SIMD_CHUNK_SIZE> data{};
    };
}