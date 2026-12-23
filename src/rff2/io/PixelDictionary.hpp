//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <algorithm>
#include <bit>
#include <cassert>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "../calc/iteration_types.hpp"
#include "../parallel/ParallelRange.hpp"
#include "vulkan-helper/hash/BoostHasher.hpp"

namespace merutilm::rff2 {

    /**
     * Stores the same pixels only once. A pixel consists of the iterations of each level and the decimal part. <br/>
     * There are many of the same pixels, because the image is symmetric if a Minibrot is on the center,
     * and the isolated pixels are interpolated by copying the adjacent pixel.
     */
    struct PixelDictionary {
        std::vector<uint64_t> references; // index of the distinct pixel, for each pixel
        std::vector<std::vector<uint64_t>> columns; // distinct pixels. the iterations of each level, and the decimal

        /** The distinct pixels are sorted by the first appearance. All values are compared by bits. */
        [[nodiscard]] static PixelDictionary from(std::span<const itt::ptb> iterations, size_t levels,
                                                  std::span<const double> decIterations);

        /** @return the number of distinct pixels */
        [[nodiscard]] size_t size() const { return columns.empty() ? 0 : columns.front().size(); }

        /**
         * Restores the original pixels. The lengths must be the same as the original.
         * @return false if one of the references is out of range
         */
        [[nodiscard]] bool restore(std::span<itt::ptb> iterations, std::span<double> decIterations) const;

    private:
        [[nodiscard]] static size_t hash(std::span<const itt::ptb> iterations, double decIteration);
    };

    inline PixelDictionary PixelDictionary::from(const std::span<const itt::ptb> iterations, const size_t levels,
                                                 const std::span<const double> decIterations) {
        constexpr uint32_t EMPTY = UINT32_MAX;
        const size_t len = decIterations.size();
        assert(iterations.size() == len * levels && len < EMPTY);

        const auto isSame = [&](const size_t a, const size_t b) {
            return std::bit_cast<uint64_t>(decIterations[a]) == std::bit_cast<uint64_t>(decIterations[b]) &&
                   std::ranges::equal(iterations.subspan(a * levels, levels), iterations.subspan(b * levels, levels));
        };

        // open addressing, at least half of the slots are empty
        std::vector<uint32_t> slots(std::bit_ceil(len * 2 + 1), EMPTY);
        std::vector<uint32_t> firstPixels;
        PixelDictionary result;
        result.references.resize(len);
        for (size_t i = 0; i < len; ++i) {
            size_t slot = hash(iterations.subspan(i * levels, levels), decIterations[i]) & (slots.size() - 1);
            while (slots[slot] != EMPTY && !isSame(firstPixels[slots[slot]], i)) {
                slot = (slot + 1) & (slots.size() - 1);
            }
            if (slots[slot] == EMPTY) {
                slots[slot] = static_cast<uint32_t>(firstPixels.size());
                firstPixels.push_back(static_cast<uint32_t>(i));
            }
            result.references[i] = slots[slot];
        }

        result.columns.assign(levels + 1, std::vector<uint64_t>(firstPixels.size()));
        for (size_t i = 0; i < firstPixels.size(); ++i) {
            for (size_t j = 0; j < levels; ++j) {
                result.columns[j][i] = iterations[firstPixels[i] * levels + j];
            }
            result.columns[levels][i] = std::bit_cast<uint64_t>(decIterations[firstPixels[i]]);
        }
        return result;
    }

    inline bool PixelDictionary::restore(const std::span<itt::ptb> iterations,
                                         const std::span<double> decIterations) const {
        const size_t len = references.size();
        const size_t levels = columns.size() - 1;
        assert(iterations.size() == len * levels && decIterations.size() == len);
        if (std::ranges::any_of(references, [this](const uint64_t v) { return v >= size(); }))
            return false;

        ParallelRange::dispatch(len, [&](const size_t begin, const size_t end) {
            for (size_t i = begin; i < end; ++i) {
                for (size_t j = 0; j < levels; ++j) {
                    iterations[i * levels + j] = columns[j][references[i]];
                }
                decIterations[i] = std::bit_cast<double>(columns[levels][references[i]]);
            }
        });
        return true;
    }

    inline size_t PixelDictionary::hash(const std::span<const itt::ptb> iterations, const double decIteration) {
        size_t seed = 0;
        // The lower bits of the decimal are mostly zero, so it must be hashed, and mixed before the iterations.
        // Otherwise, the slots are concentrated and it becomes extremely slow.
        vkh::BoostHasher::hash(std::hash<double>()(decIteration), &seed);
        for (const itt::ptb v: iterations) {
            vkh::BoostHasher::hash(std::hash<itt::ptb>()(v), &seed);
        }
        return seed;
    }
} // namespace merutilm::rff2
