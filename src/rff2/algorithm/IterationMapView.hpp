//
// Created by Claude Opus 5.6 on 2026-12-24.
//

#pragma once
#include <cstdint>
#include <span>

#include "../calc/iteration_types.hpp"

namespace merutilm::rff2 {

    /** All pixels of the image. The original data must be alive while using this. */
    struct IterationMapView {
        uint32_t width;
        uint32_t height;
        std::span<const double> logIterations;
        std::span<const itt::ptb> iterations;
        size_t levels; // length of iterations per pixel, 0 if it is unavailable
        std::span<const double> decIterations;
        double logMaxIteration;

        [[nodiscard]] size_t getIndex(const uint32_t x, const uint32_t y) const {
            return static_cast<size_t>(y) * width + x;
        }

        /** The iterations of each level, or empty if it is unavailable. */
        [[nodiscard]] std::span<const itt::ptb> getIterations(const size_t index) const {
            return levels > 0 ? iterations.subspan(index * levels, levels) : std::span<const itt::ptb>();
        }

        [[nodiscard]] double getDecIteration(const size_t index) const { return levels > 0 ? decIterations[index] : 0; }
    };
} // namespace merutilm::rff2
