//
// Created by Merutilm on 11/28/26.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include "../algorithm/MPAInfo.hpp"
#include "../algorithm/PA.h"
#include "../calc/templates.hpp"
#include "CachedMemoryPool.h"
#include "HNREReferenceChain.hpp"

namespace merutilm::rff2 {
    template<Number Num>
    class HNREMPAView;

    template<Number Num>
    struct HNREMPAData {
        const HNREReferenceChain<Num> *hnreTarget = nullptr;
        Num dcMax = Num(0); // the table is available only if dc is not larger than this
        CachedMemoryPool *pool = nullptr;
        MPAInfo info;

        // buffer offset
        size_t tableOffset = 0;
        size_t mapperOffset = 0;
        size_t tableSize = 0;
        size_t mapperSize = 0;

        PA<Num> &interpretPA(const size_t index) const {
            assert(index < tableSize);
            return pool->mpaTable.interpret<PA<Num>>(tableOffset + index);
        }

        MPAIndexMapper &interpretMapper(const size_t index) const {
            assert(index < mapperSize);
            return pool->flattenIndexMapper.interpret<MPAIndexMapper>(mapperOffset + index);
        }

        std::span<PA<Num>> interpretPA(const size_t index, const size_t len) const {
            assert(index + len <= tableSize);
            return pool->mpaTable.interpret<PA<Num>>(tableOffset + index, len);
        }
        std::span<MPAIndexMapper> interpretMapper(const size_t index, const size_t len) const {
            assert(index + len <= mapperSize);
            return pool->flattenIndexMapper.interpret<MPAIndexMapper>(mapperOffset + index, len);
        }

        [[nodiscard]] HNREMPAView<Num> makeMPAView() const;
    };
}