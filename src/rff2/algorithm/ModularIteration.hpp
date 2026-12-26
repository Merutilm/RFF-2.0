//
// Created by Claude Opus 5.6 on 2026-12-22.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <mutex>
#include <optional>
#include <span>
#include <thread>
#include <vector>

#include "../calc/iteration_types.hpp"
#include "../constants/FractalConstants.hpp"
#include "../parallel/ParallelDispatcher.h"
#include "../settings/ShaderSettings.h"
#include "../util/FrtDecimalizeIterationMethodUtil.h"
#include "HNREPeriodMat.hpp"
#include "IterationMapView.hpp"
#include "IterationRange.hpp"

namespace merutilm::rff2 {

    /**
     * The channels which require the iteration modulo their own length.
     * The order must be the same as IMC_* in enums.glsl.
     */
    enum class ModularChannel : uint32_t { PALETTE, STRIPE1, STRIPE2, SLOPE };

    constexpr static size_t MODULAR_CHANNELS = 4;
    // the video has one more channel after the others. See VideoPalette
    constexpr static size_t NEXT_PALETTE_CHANNEL = MODULAR_CHANNELS; // Same as IMC_NEXT_PALETTE of the shader
    constexpr static size_t VIDEO_MODULAR_CHANNELS = MODULAR_CHANNELS + 1;
    using ModularLengths = std::array<double, VIDEO_MODULAR_CHANNELS>;

    /** The periods of the palette, if they are picked for each pixel. See PaletteLayerIteration */
    struct PaletteLayerKey {
        double interval = 0; // the shortest period, 0 if it is not used
        // The multiplier from each period to the next one. If it is looped, the last one is the multiplier to the first
        // period of the next loop
        std::vector<uint32_t> multipliers;
        bool looped = false;
        float logHiddenEnd = 0; // log10 of hiddenEnd of the palette
        ShdPalSingleIterationColoringMethod singleIterationColoring = ShdPalSingleIterationColoringMethod::NORMAL;

        static PaletteLayerKey from(const ShdPaletteSettings &palette, const std::span<const ShdPaletteLayer> layers) {
            if (!palette.isPickedByPixel())
                return {};
            PaletteLayerKey result = {.interval = palette.iterationInterval,
                                      .looped = palette.isLooped(),
                                      .logHiddenEnd = std::log10(palette.hiddenEnd),
                                      .singleIterationColoring = palette.singleIterationColoring};
            for (size_t i = 0; i < layers.size() - (result.looped ? 0 : 1); ++i) {
                result.multipliers.push_back(layers[i].nextMultiplier);
            }
            return result;
        }

        [[nodiscard]] bool isUsed() const { return interval > 0; }

        bool operator==(const PaletteLayerKey &) const = default;
    };

    /**
     * What the modular values depend on, except for the iteration itself.
     * The channel which has zero length is inactive, and the shader uses the log-iteration instead.
     * The slope has no length, so it is 1 if the channel is active. The palette also uses it to select the level.
     */
    struct ModularIterationKey {
        ModularLengths lengths{};
        // The difference from the base pixel is used instead of the iteration, except for the slope.
        // The slope requires only the range of the difference.
        std::array<bool, VIDEO_MODULAR_CHANNELS> automatic{};
        ShdPalSingleIterationColoringMethod singleIterationColoring = ShdPalSingleIterationColoringMethod::NORMAL;
        PaletteLayerKey paletteLayers;

        static ModularIterationKey from(const ShaderSettings &shader) {
            using enum ShdIterationColoringMethod;
            const auto &[palette, stripe, surface] = std::tie(shader.palette, shader.stripe, shader.surface);
            const bool useStripe = stripe.stripeType != ShdStripeType::NONE && stripe.iterationColoring == LINEAR;
            // The automatic interval is changed while computing, so its divisor is constant and greater than all cycles.
            // It must be a multiple of the maximum interval.
            // period : how many times it is multiplied to be the period of the colors
            const auto getLength = [](const ShdAutoIntervalSettings &autoInterval, const double cycles,
                                      const double interval, const double period = 1) {
                return autoInterval.use
                               ? std::min(Constants::Fractal::AUTO_INTERVAL_MODULAR_MULTIPLIER *
                                                  std::ceil(cycles / period) * period *
                                                  std::pow(10.0, autoInterval.maxLogInterval),
                                          Constants::Fractal::MAX_MODULAR_LENGTH)
                               : interval;
            };
            // the rank requires the difference itself, so it must not be reduced
            constexpr ShdAutoIntervalSettings UNLIMITED = {.use = true};
            const std::vector<ShdPaletteLayer> layers = palette.createLayers();
            return {
                    .lengths = {palette.iterationColoring == LINEAR
                                        ? getLength(palette.isEqualized() ? UNLIMITED : palette.autoInterval,
                                                    palette.isEqualized() ? 1 : palette.autoIntervalCycles,
                                                    palette.iterationInterval * layers.back().period,
                                                    layers.back().period)
                                        : 0,
                                useStripe ? getLength(stripe.autoInterval, stripe.firstIntervalCycles,
                                                      stripe.firstInterval)
                                          : 0,
                                useStripe ? getLength(stripe.autoInterval, stripe.secondIntervalCycles,
                                                      stripe.secondInterval)
                                          : 0,
                                shader.isGradientUsed() ? 1.0 : 0.0},
                    .automatic = {palette.autoInterval.use && palette.iterationColoring == LINEAR,
                                  stripe.autoInterval.use && useStripe, stripe.autoInterval.use && useStripe,
                                  (surface.autoInterval.use && surface.depth != 0) ||
                                          (shader.edgeGlow.autoInterval.use && shader.edgeGlow.isUsed())},
                    .singleIterationColoring = palette.singleIterationColoring,
                    .paletteLayers = PaletteLayerKey::from(palette, layers)};
        }

        [[nodiscard]] static bool isPalette(const size_t channel) {
            return channel == static_cast<size_t>(ModularChannel::PALETTE);
        }

        [[nodiscard]] bool isActive(const size_t channel) const { return lengths[channel] > 0; }

        /**
         * Whether the channel is active and has the remainder. The slope has IterationGradient instead of it, and the
         * palette has PaletteLayerIteration if its periods are picked for each pixel.
         */
        [[nodiscard]] bool isRemainder(const size_t channel) const {
            return isActive(channel) && channel != static_cast<size_t>(ModularChannel::SLOPE) &&
                   !(isPalette(channel) && paletteLayers.isUsed());
        }

        /** Whether the palette is active, and its periods are picked for each pixel. */
        [[nodiscard]] bool isPaletteLayered() const {
            return isActive(static_cast<size_t>(ModularChannel::PALETTE)) && paletteLayers.isUsed();
        }

        /** Whether the value of the channel is the difference from the base pixel. */
        [[nodiscard]] bool isDifference(const size_t channel) const { return automatic[channel]; }

        [[nodiscard]] bool usesDifference() const { return std::ranges::find(automatic, true) != automatic.end(); }

        /** Whether the values of the given channel, generated by the other key, can be used as it is. */
        bool operator==(const ModularIterationKey &) const = default;
    };

    /** The pixel which the differences are based on. */
    struct IterationBase {
        std::vector<itt::ptb> iterations; // iterations of each level
        dex offset = dex::ZERO; // added to all differences, to share the base with the other map

        [[nodiscard]] bool isEmpty() const { return iterations.empty(); }

        /** Whether the pixel has the iterations of each level, and it is escaped. */
        [[nodiscard]] static bool isAvailable(const std::span<const itt::ptb> iterations, const double logIteration,
                                              const double logMaxIteration) {
            return logIteration > 0 && logIteration < logMaxIteration &&
                   std::ranges::any_of(iterations, [](const itt::ptb v) { return v != 0; }) &&
                   iterations[0] != itt::PTB_MAX;
        }

        /** Uses the first available pixel, or empty if it does not exist. */
        [[nodiscard]] static IterationBase from(const IterationMapView &map) {
            for (size_t i = 0; map.levels > 0 && i < map.logIterations.size(); ++i) {
                if (const auto raw = map.getIterations(i); isAvailable(raw, map.logIterations[i], map.logMaxIteration))
                    return {.iterations = {raw.begin(), raw.end()}};
            }
            return {};
        }
    };

    /**
     * iteration = it[0] + it[1] * P[0] + it[2] * P[1] + ... + decimal,
     * where P[i] is the merged period of level i.
     * Every P[i] is reduced in advance, so the result is available even if the iteration is not representable.
     */
    class ModularIteration {
        ModularIterationKey key;
        HNREPeriodMat periodMat;
        std::array<std::vector<double>, VIDEO_MODULAR_CHANNELS> modularPeriods;
        bool useDex = false;
        IterationBase base;
        dex baseIteration = dex::ZERO; // (iteration of the base) - offset, rounded to dex
        ModularLengths baseRemainders{};

    public:
        ModularIteration() = default;

        explicit ModularIteration(const ModularIterationKey &key, const HNREPeriodMat &periodMat) :
            key(key), periodMat(periodMat), useDex(periodMat.isDexRequired()) {
            for (size_t i = 0; i < VIDEO_MODULAR_CHANNELS; ++i) {
                if (key.isRemainder(i))
                    FrtDecimalizeIterationMethodUtil::getModularPeriods(modularPeriods[i], periodMat, key.lengths[i]);
            }
        }

        [[nodiscard]] const ModularIterationKey &getKey() const { return key; }

        [[nodiscard]] const IterationBase &getBase() const { return base; }

        [[nodiscard]] const HNREPeriodMat &getPeriodMat() const { return periodMat; }

        [[nodiscard]] const dex &getBaseIteration() const { return baseIteration; }

        /** (the difference from this base) - (the difference from the other base), it is the same for all pixels. */
        [[nodiscard]] dex calcBaseOffset(const ModularIteration &other) const {
            if (base.isEmpty() || base.iterations.size() != other.base.iterations.size() ||
                !periodMat.isCompatible(other.periodMat))
                return other.baseIteration - baseIteration;
            return periodMat.calcDifference<dex>(other.base.iterations, base.iterations) + base.offset -
                   other.base.offset;
        }

        /** The pixels which are computed before must be computed again. */
        void setBase(IterationBase newBase) {
            base = std::move(newBase);
            baseIteration = dex::ZERO;
            baseRemainders = {};
            if (base.isEmpty())
                return;

            const std::vector<itt::ptb> zero(base.iterations.size());
            baseIteration = periodMat.calcDifference<dex>(base.iterations, zero) - base.offset;
            for (size_t i = 0; i < VIDEO_MODULAR_CHANNELS; ++i) {
                if (key.isRemainder(i)) {
                    baseRemainders[i] = FrtDecimalizeIterationMethodUtil::getPaletteOffsetFromIteration(
                                                modularPeriods[i], base.iterations, 0, key.lengths[i]) -
                                        toRemainder(base.offset, key.lengths[i]);
                }
            }
        }

        /**
         * The difference from the base, without the decimal part. The result is exact unless it is too large, regardless
         * of the size of the iteration.
         * @return empty if there is no base, or the pixel has only the log-iteration
         */
        [[nodiscard]] std::optional<dex> calcDifference(const std::span<const itt::ptb> iterations,
                                                        const double logIteration, const double logMaxIteration) const {
            if (base.isEmpty() || !IterationBase::isAvailable(iterations, logIteration, logMaxIteration))
                return std::nullopt;
            const dex difference = useDex ? periodMat.calcDifference<dex>(iterations, base.iterations)
                                          : dex(periodMat.calcDifference<double>(iterations, base.iterations));
            return difference + base.offset;
        }

        /** Same as the other overload, but the decimal part of the pixel is included. */
        [[nodiscard]] std::optional<dex> calcDifference(const IterationMapView &map, const size_t index) const {
            const auto difference = calcDifference(map.getIterations(index), map.logIterations[index],
                                                   map.logMaxIteration);
            return difference ? std::optional(*difference + map.getDecIteration(index)) : std::nullopt;
        }

        /**
         * @param iterations the iteration of each level. It is considered as unavailable if empty or all of them are
         * zero (e.g. unfinished pixels of the map file), and then restored from the log-iteration.
         * @param difference the result of calcDifference()
         * @return the remainder of the iteration, or the difference from the base if the channel is automatic. The
         * difference can be negative, and it is also reduced only if it is larger than the length.
         */
        [[nodiscard]] double compute(const size_t channel, const std::span<const itt::ptb> iterations,
                                     const double decIteration, const double logIteration,
                                     const double logMaxIteration, const std::optional<dex> &difference) const {
            if (!key.isActive(channel) || logIteration <= 0 || logIteration >= logMaxIteration)
                return 0;

            const double length = key.lengths[channel];
            const bool available = std::ranges::any_of(iterations, [](const itt::ptb v) { return v != 0; });

            if (available && iterations[0] == itt::PTB_MAX)
                return 0;

            // the decimal part is not always in the range of 0 to 1
            const double value = available ? decIteration : IterationRange::toLimitedIteration(logIteration);
            const double carry = std::floor(value);
            double decimal = value - carry;

            if (ModularIterationKey::isPalette(channel))
                decimal = toColoringDecimal(key.singleIterationColoring, decimal);

            double result;
            if (available) {
                result = FrtDecimalizeIterationMethodUtil::getPaletteOffsetFromIteration(
                        modularPeriods[channel], iterations, carry + decimal, length);
            } else {
                result = std::fmod(std::fmod(carry, length) + decimal, length);
            }
            if (key.isDifference(channel) && !base.isEmpty()) {
                const dex exact = difference ? *difference + carry + decimal : dex(carry) - baseIteration + decimal;
                return rff_math::abs(exact) < dex(length) ? static_cast<double>(exact)
                                                          : std::fmod(result - baseRemainders[channel], length);
            }
            if (result < 0)
                result += length;
            return result < length ? result : 0;
        }

        /** Applies the coloring method to the decimal part of the iteration, 0 to 1. */
        [[nodiscard]] static double toColoringDecimal(const ShdPalSingleIterationColoringMethod method,
                                                      const double decimal) {
            switch (method) {
                using enum ShdPalSingleIterationColoringMethod;
                case NONE:
                    return 0;
                case REVERSED:
                    return 1 - decimal;
                default:
                    return decimal;
            }
        }

        /**
         * Computes all channels of the pixel, except for the slope and the layered palette.
         * @param out the inactive channels are not changed
         * @return the difference from the base including the decimal part, or empty if it is unavailable
         */
        std::optional<dex> computePixel(const std::array<double *, VIDEO_MODULAR_CHANNELS> &out,
                                        const std::span<const itt::ptb> iterations, const double decIteration,
                                        const double logIteration, const double logMaxIteration) const {
            const std::optional<dex> difference = calcDifference(iterations, logIteration, logMaxIteration);
            for (size_t c = 0; c < VIDEO_MODULAR_CHANNELS; ++c) {
                if (key.isRemainder(c))
                    *out[c] = compute(c, iterations, decIteration, logIteration, logMaxIteration, difference);
            }
            return difference ? std::optional(*difference + decIteration) : std::nullopt;
        }

        /**
         * The length of all arrays must be width * height. out[channel] is skipped if the channel is inactive, or it is
         * the slope or the layered palette.
         * @return the range of the computed pixels
         */
        IterationRange computeAll(const std::array<std::span<double>, VIDEO_MODULAR_CHANNELS> &out,
                                  const IterationMapView &map) const {
            std::mutex rangeMutex;
            IterationRange range;
            auto func = [&](const SIMDChunk &chunk) {
                IterationRange chunkRange;
                for (uint32_t k = 0; k < chunk.validLen; ++k) {
                    const size_t i = map.getIndex(chunk.data[k].x, chunk.data[k].y);
                    const double logIteration = map.logIterations[i];
                    if (logIteration < 0)
                        continue; // not computed yet, keep the default value

                    std::array<double *, VIDEO_MODULAR_CHANNELS> pixel{};
                    for (size_t c = 0; c < VIDEO_MODULAR_CHANNELS; ++c) {
                        if (key.isRemainder(c))
                            pixel[c] = &out[c][i];
                    }
                    const std::optional<dex> difference = computePixel(
                            pixel, map.getIterations(i), map.getDecIteration(i), logIteration, map.logMaxIteration);
                    chunkRange.append(i, logIteration, map.logMaxIteration, difference);
                }
                std::scoped_lock lock(rangeMutex);
                range.merge(chunkRange);
            };

            // it must not be interrupted by the fractal calculation, so uses its own state
            ParallelRenderState state;
            constexpr uint32_t BLOCK_SIZE = 64;
            ParallelDispatcher(state, static_cast<uint16_t>(map.width), static_cast<uint16_t>(map.height),
                               std::max(1u, std::thread::hardware_concurrency()), BLOCK_SIZE, std::move(func))
                    .dispatch();
            return range;
        }

    private:
        [[nodiscard]] static double toRemainder(const dex &value, const double length) {
            return rff_math::abs(value) < dex(length) ? static_cast<double>(value)
                                                      : std::fmod(static_cast<double>(value), length);
        }
    };
} // namespace merutilm::rff2
