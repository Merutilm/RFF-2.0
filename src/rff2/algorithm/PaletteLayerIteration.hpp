//
// Created by Claude Opus 5.6 on 2026-12-25.
//

#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <gmp.h>
#include <limits>
#include <numbers>
#include <span>
#include <thread>
#include <vector>

#include "../calc/iteration_types.hpp"
#include "../calc/rff_math.hpp"
#include "../constants/FractalConstants.hpp"
#include "../parallel/ParallelDispatcher.h"
#include "HNREPeriodMat.hpp"
#include "IterationGradient.hpp"
#include "IterationMapView.hpp"
#include "ModularIteration.hpp"

namespace merutilm::rff2 {

    /**
     * Picks the shortest visible period of the palette for each pixel, and stores only the position in the periods from
     * it to MAX_PALETTE_PERIOD_RANGE times it. The number of the periods in the image is not limited.
     *
     * The value is (index of the period) + (iteration mod L) / L, where L is the longest one of the stored periods.
     * The index is counted from the loop of the palette which has the first stored period.
     *
     * The periods of the palette divide the longer ones, so the period of each level is written in the mixed radix of
     * them. All digits are integers, so the remainder is exact even if the iterations are extremely large.
     */
    class PaletteLayerIteration {

        PaletteLayerKey key;
        size_t levels = 0; // of the period matrix
        size_t firstPeriod = 0; // index of the shortest stored period, the shorter ones are always hidden
        std::vector<float> logPeriods; // of the periods which can be picked, the ratio to the unit of the period matrix
        std::vector<uint32_t> longestIndices; // index of the longest period, stored together with each period
        std::vector<double> inversePeriods; // 1 / period
        // [period * (levels + 1) + i], (the unit of level i mod period) / period in the unit of 2^-64. So the product of
        // this and the iterations is reduced automatically by the overflow
        std::vector<uint64_t> unitRatios;

    public:
        constexpr static double NOT_COMPUTED = -1; // the shader uses the log-iteration instead of this

        // same as PALETTE_RATE_SAMPLES of the shader
        constexpr static uint32_t RATE_SAMPLES = 15;

        PaletteLayerIteration() = default;

        explicit PaletteLayerIteration(const PaletteLayerKey &key, const HNREPeriodMat &periodMat) :
            key(key), levels(periodMat.levels()) {
            if (!key.isUsed() || levels == 0)
                return;

            // the iterations of the highest level are also included
            constexpr double MARGIN = 20;
            const dex unit = periodMat.getUnit();
            const dex shortest = skipHiddenPeriods(unit);

            generatePeriods(rff_math::log10(shortest / unit),
                            rff_math::log10(periodMat.mergedPeriodArray().back() / unit) + MARGIN);
            generateUnitRatios(periodMat, shortest);
        }

        /** Whether the pixels can be computed by this. */
        [[nodiscard]] bool isAvailable() const { return !unitRatios.empty(); }

        /** The number of the skipped loops of the palette, the indices of the periods are counted from the end of them. */
        [[nodiscard]] size_t getSkippedLoops() const {
            return firstPeriod == 0 ? 0 : firstPeriod / key.multipliers.size();
        }

        /** The gradient of this many pixels around the pixel is required. */
        [[nodiscard]] static uint32_t getRateRadius(const uint32_t height) {
            return static_cast<uint32_t>(std::ceil(calcRateRadius(height)));
        }

        /**
         * Computes the columns xBegin to xEnd (exclusive).
         * @param out the length must be width * height
         * @param gradients result of IterationGradient
         */
        void computeColumns(const std::span<double> out, const std::span<const double> gradients,
                            const IterationMapView &map, const uint32_t xBegin, const uint32_t xEnd,
                            const uint32_t threads = std::max(1u, std::thread::hardware_concurrency())) const {
            if (xBegin >= xEnd)
                return;

            const uint32_t radius = getRateRadius(map.height);
            const uint32_t rateBegin = xBegin - std::min(xBegin, radius);
            const uint32_t rateEnd = std::min(xEnd + radius, map.width);
            const uint32_t rateWidth = rateEnd - rateBegin;

            std::vector<float> rates(static_cast<size_t>(rateWidth) * map.height);
            dispatch(rateWidth, map.height, threads, [&](const uint32_t x, const uint32_t y) {
                rates[static_cast<size_t>(y) * rateWidth + x] = calcLogRate(gradients[map.getIndex(rateBegin + x, y)]);
            });

            const auto offsets = createRateOffsets(map.height);
            const auto weights = createRateWeights();
            const float maxWeight = calcMaxCenterWeight(map.width, map.height);

            dispatch(xEnd - xBegin, map.height, threads, [&](const uint32_t dx, const uint32_t y) {
                const uint32_t x = xBegin + dx;
                const float weight = calcCenterWeight(x, y, map.width, map.height);
                const float scale = weight / maxWeight;

                std::array<float, RATE_SAMPLES> samples{};
                for (size_t i = 0; i < RATE_SAMPLES; ++i) {
                    const int px = std::clamp(static_cast<int>(x) + static_cast<int>(std::round(scale * offsets[i][0])),
                                              0, static_cast<int>(map.width) - 1);
                    const int py = std::clamp(static_cast<int>(y) + static_cast<int>(std::round(scale * offsets[i][1])),
                                              0, static_cast<int>(map.height) - 1);
                    const float rate = rates[static_cast<size_t>(py) * rateWidth + (px - rateBegin)];
                    samples[i] = i > 0 && rate == RATE_UNAVAILABLE ? samples[0] : rate;
                }

                const size_t index = map.getIndex(x, y);
                out[index] = samples[0] == RATE_UNAVAILABLE
                                     ? NOT_COMPUTED
                                     : compute(map, index, calcAverageLogRate(samples, weights) + std::log10(weight));
            });
        }

    private:
        // greater than all rates
        constexpr static float RATE_UNAVAILABLE = 1e9f;

        /**
         * log10 of how many times the period is repeated in the height of the image. Same as palette_get_log_repetition()
         * logRate - logPeriod : log10 of how many times the period is repeated between the adjacent pixels
         */
        [[nodiscard]] static float calcLogRepetition(const float logRate, const float logPeriod, const uint32_t height) {
            const float logHeight = std::log10(static_cast<float>(height));

            return logRate - logPeriod + logHeight;
        }

        /** Whether the shorter periods are completely hidden, lower_hidden of palette_get_period_strength() is 1. */
        [[nodiscard]] bool isLowerHidden(const float logRepetition) const {
            return logRepetition >= key.logHiddenEnd;
        }

        /**
         * @param logRate log10 of the difference between the adjacent pixels
         * @return the longest period which completely hides the shorter ones, or the shortest one if it does not exist
         */
        [[nodiscard]] uint32_t pickPeriod(const float logRate, const uint32_t height) const {
            // The shader can use the slightly smaller difference because of the rounding error, so the shorter one is picked.
            // The colors are not changed because it is hidden.
            constexpr float LOG_MARGIN = 1;

            // the shorter one is repeated more, so all periods before this hide the shorter ones
            const auto it = std::ranges::partition_point(logPeriods, [&](const float logPeriod) {
                return isLowerHidden(calcLogRepetition(logRate, logPeriod, height) - LOG_MARGIN);
            });

            return static_cast<uint32_t>(std::max<int64_t>(it - logPeriods.begin() - 1, 0));
        }

        [[nodiscard]] double compute(const IterationMapView &map, const size_t index, const float logRate) const {
            const std::span<const itt::ptb> iterations = map.getIterations(index);
            if (!IterationBase::isAvailable(iterations, map.logIterations[index], map.logMaxIteration))
                return NOT_COMPUTED;

            const uint32_t picked = pickPeriod(logRate, map.height);
            const uint32_t longest = longestIndices[picked];
            const std::span<const uint64_t> ratios =
                    std::span(unitRatios).subspan(longest * (levels + 1), iterations.size());

            uint64_t position = 0;

            for (size_t i = 0; i < iterations.size(); ++i) {
                position += iterations[i] * ratios[i];
            }

            // the decimal part is not always in the range of 0 to 1
            const double value = map.getDecIteration(index);
            const double carry = std::floor(value);
            const double rest = (carry + ModularIteration::toColoringDecimal(key.singleIterationColoring, value - carry)) *
                                inversePeriods[longest];
            constexpr double MAX_RATIO = 1 - 0x1p-53;

            position += static_cast<uint64_t>(std::clamp(rest - std::floor(rest), 0.0, MAX_RATIO) * 0x1p64);

            // The ratio uses all digits which the index does not use, because the palette can have many colors. It must not
            // be rounded up to 1
            const size_t period = firstPeriod - getSkippedLoops() * key.multipliers.size() + picked;
            const int ratioBits = std::numeric_limits<double>::digits - std::bit_width(period);
            return static_cast<double>(period) + std::ldexp(static_cast<double>(position >> (64 - ratioBits)), -ratioBits);
        }

        [[nodiscard]] uint32_t getMultiplier(const size_t index) const {
            return key.multipliers[index % key.multipliers.size()];
        }

        /** Whether the period of the given index has the longer one. */
        [[nodiscard]] bool hasNext(const size_t index) const { return key.looped || index < key.multipliers.size(); }

        /**
         * The difference between the pixels is a multiple of the unit, so the periods much shorter than it are always
         * hidden. The number of them is proportional to the zoom in the HNRE loop, so they must not be generated.
         * If the unit is 1, nothing is skipped.
         * @param unit the iterations of a single step of the lowest level
         * @return the shortest period which is not skipped
         */
        [[nodiscard]] dex skipHiddenPeriods(const dex unit) {
            constexpr double MARGIN = 8;
            const double maxLogPeriod = rff_math::log10(unit) - MARGIN;
            dex period(key.interval);
            dex loopMultiplier = dex::ONE;

            for (const uint32_t multiplier: key.multipliers) {
                loopMultiplier = rff_math::try_normalized_value(loopMultiplier * dex(static_cast<double>(multiplier)));
            }

            const double logLoop = rff_math::log10(loopMultiplier);
            if (!key.looped || logLoop <= 0)
                return period;

            const double loops = std::floor((maxLogPeriod - rff_math::log10(period)) / logLoop);
            if (loops > 0) {
                const auto count = static_cast<size_t>(loops);
                period = rff_math::try_normalized_value(period * rff_math::pow(loopMultiplier, count));
                firstPeriod = count * key.multipliers.size();
            }

            dex next = period * dex(static_cast<double>(getMultiplier(firstPeriod)));
            while (rff_math::log10(next) <= maxLogPeriod) {
                period = rff_math::try_normalized_value(next);
                ++firstPeriod;
                next = period * dex(static_cast<double>(getMultiplier(firstPeriod)));
            }

            return period;
        }

        /**
         * Both of the arguments are the ratio to the unit of the period matrix.
         * @param minLogPeriod log10 of the first period
         * @param maxLogPeriod the longer ones are not required, except for the ones stored together
         */
        void generatePeriods(const double minLogPeriod, const double maxLogPeriod) {
            constexpr size_t MAX_PERIODS = 65536;
            double logPeriod = minLogPeriod;
            bool required = true;

            for (size_t i = firstPeriod; required; ++i) {
                logPeriods.push_back(static_cast<float>(logPeriod));

                size_t longest = i;
                uint64_t range = 1;
                while (hasNext(longest) &&
                       range * getMultiplier(longest) <= Constants::Fractal::MAX_PALETTE_PERIOD_RANGE) {
                    range *= getMultiplier(longest);
                    ++longest;
                }

                longestIndices.push_back(static_cast<uint32_t>(longest - firstPeriod));
                required = hasNext(i) && logPeriod <= maxLogPeriod && logPeriods.size() < MAX_PERIODS;
                if (required)
                    logPeriod += std::log10(getMultiplier(i));
            }
        }

        /** @param shortest the first period */
        void generateUnitRatios(const HNREPeriodMat &periodMat, const dex shortest) {
            const size_t periods = longestIndices.back() + 1;
            inversePeriods.resize(periods);
            inversePeriods[0] = static_cast<double>(dex::ONE / shortest);

            for (size_t i = 1; i < periods; ++i) {
                inversePeriods[i] = inversePeriods[i - 1] / getMultiplier(firstPeriod + i - 1);
            }

            // the first period is divided to integers, and the iterations are multiplied by 2^scale to be integers
            std::vector<uint32_t> radices;
            const bool skipped = firstPeriod > 0;
            const uint32_t scale = skipped ? appendSkippedRadices(radices) : appendIntervalRadices(radices);
            const size_t intervalRadices = radices.size();

            for (size_t i = 0; i + 1 < periods; ++i) {
                radices.push_back(getMultiplier(firstPeriod + i));
            }

            // the unit of the lowest level is the product of the omitted periods, and the others are the periods of the matrix
            std::vector digits(levels + 1, std::vector<uint64_t>(radices.size()));
            digits[0] = skipped ? createLowestUnit(radices, static_cast<double>(periodMat.getUnit() / shortest), scale)
                                : createLowestUnit(radices, periodMat.getOmittedPeriods(), scale);
            unitRatios.resize(periods * (levels + 1));

            for (size_t i = 0; i <= levels; ++i) {
                itt::uint128_t carry = 0;
                uint64_t ratio = 0;

                for (size_t k = 0; k < radices.size(); ++k) {
                    if (k >= intervalRadices)
                        unitRatios[(k - intervalRadices) * (levels + 1) + i] = ratio;

                    for (size_t j = 0; j < i; ++j) {
                        carry += static_cast<itt::uint128_t>(digits[j][k]) * periodMat.getLevelPeriod(i - 1)[j];
                    }

                    if (i > 0) {
                        digits[i][k] = static_cast<uint64_t>(carry % radices[k]);
                        carry /= radices[k];
                    }
                    ratio = static_cast<uint64_t>(((static_cast<itt::uint128_t>(digits[i][k]) << 64) + ratio) / radices[k]);
                }

                unitRatios[(periods - 1) * (levels + 1) + i] = ratio;
            }
        }

        /** @return the digits of (product of the omitted periods) * 2^scale */
        [[nodiscard]] static std::vector<uint64_t> createLowestUnit(const std::span<const uint32_t> radices,
                                                                    const HNREOmittedPeriods &omittedPeriods,
                                                                    const uint32_t scale) {
            std::vector<uint64_t> digits(radices.size());
            mpz_t remained, modulus;
            mpz_init(remained);
            mpz_init_set_ui(modulus, 1);

            // the higher digits are zero if the modulus is longer than the result
            const double resultBits = rff_math::log10(omittedPeriods.calcProduct()) / std::log10(2.0) + scale + 2;
            for (size_t k = 0; k < radices.size() && static_cast<double>(mpz_sizeinbase(modulus, 2)) <= resultBits; ++k) {
                mpz_mul_ui(modulus, modulus, radices[k]);
            }

            omittedPeriods.calcRemainder(remained, modulus);
            mpz_mul_2exp(remained, remained, scale);
            mpz_mod(remained, remained, modulus);

            for (size_t k = 0; k < digits.size() && mpz_sgn(remained) != 0; ++k) {
                digits[k] = mpz_tdiv_q_ui(remained, remained, radices[k]);
            }

            mpz_clears(remained, modulus, nullptr);
            return digits;
        }

        /**
         * Used if the shorter periods are skipped. All levels use the same rounded unit, so the pixels are still exact
         * to each other.
         * @param unit the ratio of the unit to the first period
         * @return the digits of unit * 2^scale
         */
        [[nodiscard]] static std::vector<uint64_t> createLowestUnit(const std::span<const uint32_t> radices,
                                                                    const double unit, const uint32_t scale) {
            std::vector<uint64_t> digits(radices.size());
            auto remained = static_cast<itt::uint128_t>(std::ldexp(unit, static_cast<int>(scale)));

            for (size_t k = 0; k < digits.size(); ++k) {
                digits[k] = static_cast<uint64_t>(remained % radices[k]);
                remained /= radices[k];
            }
            return digits;
        }

        /**
         * The first period is 1 if the shorter ones are skipped, so only the decimal part of the unit is required.
         * @return log2 of what the unit is multiplied by, to be an integer
         */
        [[nodiscard]] static uint32_t appendSkippedRadices(std::vector<uint32_t> &radices) {
            constexpr uint32_t SHIFT = 31;
            radices.insert(radices.end(), 2, 1u << SHIFT);
            return SHIFT * 2;
        }

        /**
         * Divides the interval to the product of the integers.
         * @return log2 of what the interval is multiplied by, to be an integer
         */
        [[nodiscard]] uint32_t appendIntervalRadices(std::vector<uint32_t> &radices) const {
            constexpr int MAX_SHIFT = 31;
            constexpr int MAX_SCALE = 60;
            constexpr int MANTISSA_BITS = 24; // the interval is float

            int exponent;
            auto mantissa = static_cast<uint32_t>(std::ldexp(std::frexp(key.interval, &exponent), MANTISSA_BITS));
            exponent -= MANTISSA_BITS;

            const int zeros = std::countr_zero(mantissa);
            mantissa >>= zeros;
            exponent += zeros;

            for (int remained = exponent; remained > 0; remained -= MAX_SHIFT) {
                radices.push_back(1u << std::min(remained, MAX_SHIFT));
            }

            radices.push_back(mantissa);
            return static_cast<uint32_t>(std::clamp(-exponent, 0, MAX_SCALE));
        }

        // The functions below must be the same as utils_palette.glsl

        /** Same as palette_get_rate_radius() */
        [[nodiscard]] static float calcRateRadius(const uint32_t height) {
            return std::max(static_cast<float>(height) / 288, 2.0f);
        }

        /** Same as palette_get_center_weight() */
        [[nodiscard]] static float calcCenterWeight(const uint32_t x, const uint32_t y, const uint32_t width,
                                                    const uint32_t height) {
            const auto w = static_cast<float>(width);
            const auto h = static_cast<float>(height);

            const float distance = std::hypot(static_cast<float>(x) + 0.5f - w / 2, static_cast<float>(y) + 0.5f - h / 2);
            return std::max(distance / (std::max(w, h) * Constants::Fractal::PALETTE_CENTER_RADIUS), 1.0f);
        }

        /** Same as palette_get_max_center_weight() */
        [[nodiscard]] static float calcMaxCenterWeight(const uint32_t width, const uint32_t height) {
            const auto w = static_cast<float>(width);
            const auto h = static_cast<float>(height);

            return std::hypot(w, h) / 2 / (std::max(w, h) * Constants::Fractal::PALETTE_CENTER_RADIUS);
        }

        /** Same as palette_get_rate_offset(), but at the corner of the image and not rounded yet */
        [[nodiscard]] static std::array<std::array<float, 2>, RATE_SAMPLES> createRateOffsets(const uint32_t height) {
            constexpr float GOLDEN_ANGLE = 2.3999632f;
            std::array<std::array<float, 2>, RATE_SAMPLES> result{};

            for (size_t i = 0; i < RATE_SAMPLES; ++i) {
                const auto index = static_cast<float>(i);
                const float radius = calcRateRadius(height) * std::sqrt(index / (RATE_SAMPLES - 1));
                result[i] = {radius * std::cos(index * GOLDEN_ANGLE), radius * std::sin(index * GOLDEN_ANGLE)};
            }

            return result;
        }

        [[nodiscard]] static std::array<float, RATE_SAMPLES> createRateWeights() {
            std::array<float, RATE_SAMPLES> result{};

            for (size_t i = 0; i < RATE_SAMPLES; ++i) {
                result[i] = std::exp(-static_cast<float>(i) / (RATE_SAMPLES - 1) / 0.72f);
            }

            return result;
        }

        /** Same as palette_get_log_rate(vec2) */
        [[nodiscard]] static float calcLogRate(const double gradient) {
            constexpr float MIN_LOG_RATE = -6;
            constexpr auto LN10 = std::numbers::ln10_v<float>;

            const auto [dx, dy] = std::bit_cast<std::array<float, 2>>(gradient);
            if (gradient == IterationGradient::NOT_COMPUTED || dx >= RATE_UNAVAILABLE)
                return RATE_UNAVAILABLE;

            const float x = std::abs(dx);
            const float y = std::abs(dy);
            const float logMax = std::max(x, y);

            const auto difference = [logMax](const float v) {
                return v < 0.1f ? std::expm1(v * LN10) * std::exp(-logMax * LN10)
                                : std::exp((v - logMax) * LN10) - std::exp(-logMax * LN10);
            };

            const float ratio = std::hypot(difference(x), difference(y));
            return std::max(logMax + std::log10(std::max(ratio, 1e-30f) / 8), MIN_LOG_RATE);
        }

        /** Same as palette_get_log_rate(vec2[], float), but the weight is not applied yet */
        [[nodiscard]] static float calcAverageLogRate(const std::array<float, RATE_SAMPLES> &rates,
                                                   const std::array<float, RATE_SAMPLES> &weights) {
            constexpr float MAX_DEVIATION = 3;

            const auto median3 = [](const float a, const float b, const float c) {
                return std::max(std::min(a, b), std::min(std::max(a, b), c));
            };

            std::array<float, RATE_SAMPLES / 3> v{};
            for (size_t i = 0; i < v.size(); ++i) {
                v[i] = median3(rates[i], rates[i + v.size()], rates[i + 2 * v.size()]);
            }

            const float low = std::max(std::min(v[0], v[1]), std::min(v[2], v[3]));
            const float high = std::min(std::max(v[0], v[1]), std::max(v[2], v[3]));
            const float median = median3(low, high, v[4]);

            float sum = 0;
            float weightSum = 0;

            for (size_t i = 0; i < RATE_SAMPLES; ++i) {
                sum += std::clamp(rates[i], median - MAX_DEVIATION, median + MAX_DEVIATION) * weights[i];
                weightSum += weights[i];
            }

            return sum / weightSum;
        }

        template<typename F>
            requires std::is_invocable_r_v<void, F, uint32_t, uint32_t>
        static void dispatch(const uint32_t width, const uint32_t height, const uint32_t threads, const F &func) {
            constexpr uint32_t BLOCK_SIZE = 64;

            // it must not be interrupted by the fractal calculation, so uses its own state
            ParallelRenderState state;
            ParallelDispatcher(state, static_cast<uint16_t>(width), static_cast<uint16_t>(height), threads, BLOCK_SIZE,
                               [&func](const SIMDChunk &chunk) {
                                   for (uint32_t k = 0; k < chunk.validLen; ++k) {
                                       func(chunk.data[k].x, chunk.data[k].y);
                                   }
                               })
                    .dispatch();
        }
    };
} // namespace merutilm::rff2
