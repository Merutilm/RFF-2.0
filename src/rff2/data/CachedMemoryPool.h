//
// Created by Merutilm on 2025-05-23.
//

#pragma once

#include "../algorithm/MPAIndexMapper.hpp"
#include "CachedPodVector.hpp"
#include "vulkan-helper/base/vkh.hpp"

namespace merutilm::rff2 {

    struct CachedMemoryPool {

        /**
         * flatten index table
         */
        CachedPodVector mpaTable;

        /**
         * for uncompressed table : iteration to flatten index
         * for compressed table : pulled compressed index to flatten index
         */
        CachedPodVector flattenIndexMapper;


        explicit CachedMemoryPool(vkh::WindowContext &wc) : mpaTable(wc), flattenIndexMapper(wc) {
            //empty
        }
    };
} // namespace merutilm::rff2
