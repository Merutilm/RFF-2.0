//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <type_traits>

#include "../settings/ShaderSettings.h"
#include "IterationRange.hpp"
#include "ModularIteration.hpp"

namespace merutilm::rff2 {

    /** What the automatic interval of the single channel depends on, except for the iterations. */
    struct AutoIntervalSource {
        ShdAutoIntervalSettings settings;
        ShdIterationColoringMethod iterationColoring;
        double cycles; // how many times it is repeated from the minimum to the maximum
        double animationSpeed;
        double period = 1; // the colors are the same if it is repeated this many times
    };

    /**
     * The values of the channels, the order is the same as ModularChannel. The edge glow has no values per pixel, so it
     * is not the channel. It uses the values of the slope instead.
     */
    template<typename T>
    struct AutoIntervalArray {
        std::array<T, MODULAR_CHANNELS> channels = {};
        T edgeGlow = {};

        [[nodiscard]] T &operator[](const size_t channel) { return channels[channel]; }

        [[nodiscard]] const T &operator[](const size_t channel) const { return channels[channel]; }
    };

    struct AutoIntervalSources : AutoIntervalArray<AutoIntervalSource> {
        [[nodiscard]] static AutoIntervalSources from(const ShaderSettings &shader) {
            const auto &[palette, stripe, surface] = std::tie(shader.palette, shader.stripe, shader.surface);
            constexpr auto LINEAR = ShdIterationColoringMethod::LINEAR;

            AutoIntervalSources sources;
            sources.channels = {{{palette.autoInterval, palette.iterationColoring, palette.autoIntervalCycles,
                                  palette.animationSpeed, palette.calcTotalMultiplier()},
                                 {stripe.autoInterval, stripe.iterationColoring, stripe.firstIntervalCycles,
                                  stripe.animationSpeed},
                                 {stripe.autoInterval, stripe.iterationColoring, stripe.secondIntervalCycles,
                                  stripe.animationSpeed},
                                 {surface.autoInterval, LINEAR, 1, 0}}};

            sources.edgeGlow = {shader.edgeGlow.autoInterval, LINEAR, 1, 0};
            sources.edgeGlow.settings.use &= shader.edgeGlow.isUsed();
            return sources;
        }
    };

    /**
     * The interval and its first iteration, determined by the range of the iterations.
     * The unit is same as the manual interval, so the iteration is converted by the coloring method.
     */
    struct AutoInterval {
        // the modular value can be negative. The shader compares it with -1e300.
        constexpr static double MODULAR_UNAVAILABLE = std::numeric_limits<double>::lowest();

        double length = 0; // 0 if it is not used
        double logStart = 0; // log-iteration of the first color, or the first stripe
        double modularStart = MODULAR_UNAVAILABLE; // same as logStart, but it is the value of ModularIteration
        double phase = 0; // how many times it is already repeated at the start

        [[nodiscard]] bool isActive() const { return length > 0; }

        [[nodiscard]] bool isModularAvailable() const { return modularStart > MODULAR_UNAVAILABLE; }

        /**
         * @param modularStart the modular value of the pixel which has the minimum iteration
         */
        [[nodiscard]] static AutoInterval from(const AutoIntervalSource &source, const IterationRange &range,
                                               const double modularStart) {
            const auto &[use, minLogInterval, maxLogInterval] = source.settings;
            if (!use || range.isEmpty())
                return {};
            const double logLength = std::clamp(calcLogLength(source.iterationColoring, range) -
                                                        std::log10(source.cycles),
                                                minLogInterval, std::max(minLogInterval, maxLogInterval));
            return {.length = std::pow(10.0, logLength), .logStart = range.logMin, .modularStart = modularStart};
        }

        /**
         * Sets the phase, so the start has the same color as the reference.
         * @param modularLength the divisor of modularStart, both of them must have the same base
         */
        [[nodiscard]] AutoInterval aligned(const ShdIterationColoringMethod method, const AutoInterval &reference,
                                           const double modularLength) const {
            AutoInterval result = *this;
            if (isActive() && reference.isActive())
                result.phase = reference.phase +
                               calcStartDifference(method, reference, *this, modularLength) / reference.length;
            return result;
        }

        /**
         * The start of b always has the same color if it is aligned to a.
         * @param ratio 0 to 1, the result is same as b if it is 1
         * @param modularLength the divisor of modularStart, both of them must have the same base
         */
        [[nodiscard]] static AutoInterval interpolate(const ShdIterationColoringMethod method, const AutoInterval &a,
                                                      const AutoInterval &b, const double ratio,
                                                      const double modularLength) {
            if (!a.isActive() || !b.isActive())
                return a.isActive() ? a : b;

            AutoInterval result;
            result.length = std::pow(10.0, std::lerp(std::log10(a.length), std::log10(b.length), ratio));

            const double startA = toColoringUnit(method, a.logStart);
            const double startB = toColoringUnit(method, b.logStart);
            result.logStart = toLogIteration(method, std::lerp(startA, startB, ratio));

            const double difference = calcStartDifference(method, a, b, modularLength);
            if (a.isModularAvailable() && b.isModularAvailable())
                result.modularStart = std::fmod(a.modularStart + ratio * difference, modularLength);
            const double unaligned = b.phase - a.phase - difference / a.length; // 0 if b is aligned
            result.phase = b.phase - (1 - ratio) * (difference / result.length + unaligned);
            return result;
        }

        /** Same as convert_iteration() of the shader. */
        [[nodiscard]] static double toColoringUnit(const ShdIterationColoringMethod method, const double logIteration) {
            switch (method) {
                using enum ShdIterationColoringMethod;
                case SQUARE_ROOT:
                    return std::sqrt(IterationRange::toLimitedIteration(logIteration));
                case LOG:
                    return logIteration;
                default:
                    return IterationRange::toLimitedIteration(logIteration);
            }
        }

        /** log10(max - min) in the unit of the coloring method, available even if the iteration is not representable. */
        [[nodiscard]] static double calcLogLength(const ShdIterationColoringMethod method,
                                                  const IterationRange &range) {
            if (method == ShdIterationColoringMethod::LINEAR && range.hasDifference) {
                const dex length = range.maxDifference - range.minDifference;
                return length > dex::ZERO ? rff_math::log10(length) : -Constants::Fractal::MAX_LOG_INTERVAL;
            }
            const double logMin = range.logMin;
            const double logMax = range.logMax;
            if (logMax <= logMin)
                return -Constants::Fractal::MAX_LOG_INTERVAL; // it will be replaced by the minimum length
            if (method == ShdIterationColoringMethod::LOG)
                return std::log10(logMax - logMin);
            const double scale = method == ShdIterationColoringMethod::SQUARE_ROOT ? 0.5 : 1;
            return logMax * scale + std::log10(-std::expm1((logMin - logMax) * scale * std::numbers::ln10));
        }

    private:
        /** (start of b) - (start of a) in the unit of the coloring method. */
        [[nodiscard]] static double calcStartDifference(const ShdIterationColoringMethod method, const AutoInterval &a,
                                                        const AutoInterval &b, const double modularLength) {
            const double startA = toColoringUnit(method, a.logStart);
            const double startB = toColoringUnit(method, b.logStart);
            if (!a.isModularAvailable() || !b.isModularAvailable())
                return startB - startA;

            // The modular value has the exact difference, but the number of cycles is unknown.
            // The logarithm has no meaning if its error is larger than the cycle, so uses the shortest way.
            constexpr double LOG_ERROR = 1e-12; // relative error of the iteration restored from the logarithm
            const double difference = b.modularStart - a.modularStart;
            const bool logAvailable = std::max(startA, startB) * LOG_ERROR < modularLength * 0.25;
            const double expected = logAvailable ? startB - startA : 0;
            return difference + modularLength * std::round((expected - difference) / modularLength);
        }

        [[nodiscard]] static double toLogIteration(const ShdIterationColoringMethod method, const double value) {
            switch (method) {
                using enum ShdIterationColoringMethod;
                case SQUARE_ROOT:
                    return std::log10(value) * 2;
                case LOG:
                    return value;
                default:
                    return std::log10(value);
            }
        }
    };

    using AutoIntervals = AutoIntervalArray<AutoInterval>;

    /** What the automatic intervals depend on, except for the settings. The default value has no pixels. */
    struct AutoIntervalRanges {
        std::array<IterationRange, MODULAR_CHANNELS> ranges;
        std::array<double, MODULAR_CHANNELS> modularStarts{}; // see AutoInterval::modularStart

        /**
         * @param paletteRange the range used by the palette, or empty if it is the same as the others
         * @param getModular returns the modular value of the channel and the pixel index. Called only if it is active
         */
        template<typename F>
            requires std::is_invocable_r_v<double, F, size_t, size_t>
        [[nodiscard]] static AutoIntervalRanges from(const ModularIterationKey &key, const IterationRange &wholeRange,
                                                     const IterationRange &paletteRange, F &&getModular) {
            AutoIntervalRanges result;
            for (size_t i = 0; i < MODULAR_CHANNELS; ++i) {
                const bool trimmed = i == static_cast<size_t>(ModularChannel::PALETTE) && !paletteRange.isEmpty();
                result.ranges[i] = trimmed ? paletteRange : wholeRange;
                result.modularStarts[i] = key.isRemainder(i)
                                                  ? getModular(i, result.ranges[i].minIndex)
                                                  : AutoInterval::MODULAR_UNAVAILABLE;
            }
            return result;
        }

        /** @param modularAvailable false if the modular values are not generated by the current settings */
        [[nodiscard]] AutoIntervals createIntervals(const AutoIntervalSources &sources,
                                                    const bool modularAvailable = true) const {
            AutoIntervals intervals;
            for (size_t i = 0; i < MODULAR_CHANNELS; ++i) {
                intervals[i] = AutoInterval::from(sources[i], ranges[i],
                                                  modularAvailable ? modularStarts[i]
                                                                   : AutoInterval::MODULAR_UNAVAILABLE);
            }
            intervals.edgeGlow = AutoInterval::from(sources.edgeGlow, ranges[static_cast<size_t>(ModularChannel::SLOPE)],
                                                    AutoInterval::MODULAR_UNAVAILABLE);
            return intervals;
        }
    };
} // namespace merutilm::rff2
