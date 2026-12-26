//
// Created by Claude Opus 5.6 on 2026-12-23.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <numbers>
#include <span>
#include <thread>
#include <vector>

#include "../calc/iteration_types.hpp"
#include "../parallel/ParallelDispatcher.h"
#include "ModularIteration.hpp"

namespace merutilm::rff2 {

    /**
     * The gradient of the iterations for the slope, calculated by the iterations of each level.
     * The difference of the adjacent pixels is exact, even if the iterations are too large to be restored from the
     * logarithm.
     *
     * (dx, dy) is encoded as sign(d) * log10(1 + |d|) to avoid overflow, and two floats are stored to a double.
     * d is the ratio to HNREPeriodMat::getUnit(), because the float cannot have the logarithm of the extremely large one.
     */
    class IterationGradient {
        // clockwise from left-down, same as SOBEL_OFFSETS of the shader
        constexpr static std::array<std::array<int, 2>, 8> OFFSETS = {
                {{-1, -1}, {-1, 0}, {-1, 1}, {0, 1}, {1, 1}, {1, 0}, {1, -1}, {0, -1}}};

        struct WeightedPair {
            size_t positive;
            size_t negative;
            int64_t weight;
        };

        using Axis = std::array<WeightedPair, 3>;
        // (rd + 2r + ru) - (ld + 2l + lu)
        constexpr static Axis AXIS_X = {{{6, 0, 1}, {5, 1, 2}, {4, 2, 1}}};
        // (lu + 2u + ru) - (ld + 2d + rd)
        constexpr static Axis AXIS_Y = {{{2, 0, 1}, {3, 7, 2}, {4, 6, 1}}};

        // it is greater than all encoded values
        constexpr static float NOT_COMPUTED_VALUE = 1e9f;
        constexpr static uint32_t BLOCK_SIZE = 64;

        const HNREPeriodMat &periodMat;
        IterationMapView map;
        bool useDex;

    public:
        /** The shader uses the log-iterations instead of this. */
        constexpr static double NOT_COMPUTED =
                std::bit_cast<double>(std::array{NOT_COMPUTED_VALUE, NOT_COMPUTED_VALUE});

        /** The arguments must be alive while using this. */
        explicit IterationGradient(const HNREPeriodMat &periodMat, const IterationMapView &map) :
            periodMat(periodMat), map(map), useDex(periodMat.isDexRequired()) {}

        /**
         * Generates the gradient of the columns xBegin to xEnd (exclusive). The right column of them must be computed.
         * @param out the length must be width * height
         */
        void computeColumns(const std::span<double> out, const uint32_t xBegin, const uint32_t xEnd,
                            const uint32_t threads = std::max(1u, std::thread::hardware_concurrency())) const {
            if (xBegin >= xEnd)
                return;
            auto func = [&](const SIMDChunk &chunk) {
                for (uint32_t k = 0; k < chunk.validLen; ++k) {
                    const uint32_t x = xBegin + chunk.data[k].x;
                    const uint32_t y = chunk.data[k].y;
                    out[map.getIndex(x, y)] = compute(x, y);
                }
            };
            // it must not be interrupted by the fractal calculation, so uses its own state
            ParallelRenderState state;
            ParallelDispatcher(state, static_cast<uint16_t>(xEnd - xBegin), static_cast<uint16_t>(map.height),
                               threads, BLOCK_SIZE, std::move(func))
                    .dispatch();
        }

    private:
        [[nodiscard]] double compute(const uint32_t x, const uint32_t y) const {
            std::array<size_t, OFFSETS.size()> pixels{};
            std::array<bool, OFFSETS.size()> available{};
            for (size_t i = 0; i < OFFSETS.size(); ++i) {
                const int px = std::clamp(static_cast<int>(x) + OFFSETS[i][0], 0, static_cast<int>(map.width) - 1);
                const int py = std::clamp(static_cast<int>(y) + OFFSETS[i][1], 0, static_cast<int>(map.height) - 1);
                pixels[i] = map.getIndex(px, py);
                // the pixels not computed yet are considered as flat
                if (map.logIterations[pixels[i]] < 0)
                    pixels[i] = map.getIndex(x, y);
                available[i] = IterationBase::isAvailable(map.getIterations(pixels[i]), map.logIterations[pixels[i]],
                                                          map.logMaxIteration);
            }
            const auto calc = [&](const Axis &axis) {
                return useDex ? encode(calcDifference<dex>(axis, pixels, available))
                              : encode(calcDifference<double>(axis, pixels, available));
            };
            return std::bit_cast<double>(std::array{calc(AXIS_X), calc(AXIS_Y)});
        }

        /** The iterations of each level are summed first, so the large iterations are not subtracted directly. */
        template<Number Num>
        [[nodiscard]] Num calcDifference(const Axis &axis, const std::array<size_t, OFFSETS.size()> &pixels,
                                         const std::array<bool, OFFSETS.size()> &available) const {
            thread_local std::vector<int64_t> differences;
            differences.assign(map.levels, 0);
            double rest = 0;
            for (const auto &[positive, negative, weight]: axis) {
                const size_t p = pixels[positive];
                const size_t n = pixels[negative];
                if (available[positive] && available[negative]) {
                    const std::span<const itt::ptb> lhs = map.getIterations(p);
                    const std::span<const itt::ptb> rhs = map.getIterations(n);
                    for (size_t i = 0; i < map.levels; ++i) {
                        differences[i] += weight * static_cast<int64_t>(lhs[i] - rhs[i]);
                    }
                    rest += static_cast<double>(weight) * (map.decIterations[p] - map.decIterations[n]);
                } else {
                    rest += static_cast<double>(weight) *
                            IterationRange::toLimitedDifference(map.logIterations[p], map.logIterations[n]);
                }
            }
            const Num decimal = Num(rest) / static_cast<Num>(periodMat.getUnit());
            // the map can have only the log-iterations
            return map.levels == 0 ? decimal : periodMat.expandDifference<Num>(differences) + decimal;
        }

        template<Number Num>
        [[nodiscard]] static float encode(const Num &difference) {
            constexpr double MAX_DOUBLE = 1e300;
            const Num magnitude = rff_math::abs(difference);
            const double encoded = magnitude < Num(MAX_DOUBLE)
                                           ? std::log1p(static_cast<double>(magnitude)) / std::numbers::ln10
                                           : rff_math::log10(magnitude);
            return static_cast<float>(difference < Num(0.0) ? -encoded : encoded);
        }
    };
} // namespace merutilm::rff2
