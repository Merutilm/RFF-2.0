//
// Modified by Claude Opus 5.6 on 2026-12-23.
//
#pragma once
#include <algorithm>
#include <cassert>
#include <cmath>
#include <glm/glm.hpp>
#include <span>
#include <vector>
#include "ShdAutoIntervalSettings.h"
#include "ShdIterationColoringMethod.hpp"
#include "ShdPalSingleIterationColoringMethod.h"
#include "ShdPaletteLevel.hpp"


namespace merutilm::rff2 {
    struct ShdPaletteSettings {
        std::vector<glm::vec4> colors; // all levels are placed consecutively
        glm::vec4 interiorColor;
        ShdIterationColoringMethod iterationColoring;
        ShdPalSingleIterationColoringMethod singleIterationColoring;
        float iterationInterval; // of the lowest level, same for the other intervals below
        float offsetRatio;
        float animationSpeed;

        ShdAutoIntervalSettings autoInterval = {}; // replaces iterationInterval
        double autoIntervalCycles = 1; // how many times the palette is repeated from the minimum to the maximum

        // the color is determined by the rank of the iteration, instead of the interval. Available if autoInterval is used
        bool equalize = true;
        // ratio of the lowest and the highest pixels which are ignored by autoInterval, 0 to 0.49
        float trimRatio = Constants::Fractal::DEFAULT_PALETTE_TRIM_RATIO;

        // the lowest level has the shortest period, and it must not be empty
        std::vector<ShdPaletteLevel> levels = {ShdPaletteLevel()};
        // the level is almost a single color if its period is much longer than the image, so it becomes transparent
        bool fadeHighLevels = true;

        [[nodiscard]] bool isEqualized() const { return autoInterval.use && equalize; }

        [[nodiscard]] glm::vec4 getMidColor(float rat) const;

        [[nodiscard]] size_t getLevelColorCount(size_t level) const;

        [[nodiscard]] std::span<const glm::vec4> getLevelColors(size_t level) const;

        /** (r, g, b) is weighted by the alpha, and the last element is the average of the alpha. */
        [[nodiscard]] glm::vec4 calcAverageColor(size_t level) const;

        /** Replaces the colors of the level, and moves the offsets of the higher levels. */
        void setLevelColors(size_t level, std::span<const glm::vec4> newColors);

        /**
         * Inserts the level with its colors.
         * @param level the offset of this is determined by the index
         */
        void insertLevel(size_t index, ShdPaletteLevel level, std::span<const glm::vec4> newColors);

        /** Removes the level with its colors. At least one level must be remained. */
        void removeLevel(size_t index);

        /**
         * The levels and their powers, from the shortest period. The longest ones are ignored if there are too many
         * layers or groups. If the layers are selected for each pixel, the wide gaps of the periods are filled by the
         * lower colors with the longer periods.
         */
        [[nodiscard]] std::vector<ShdPaletteLayer> createLayers() const;

        /**
         * @param maxIntermediates the maximum number of the layers which fill the gaps, the longer ones are not filled
         */
        [[nodiscard]] std::vector<ShdPaletteLayer> createLayers(size_t maxIntermediates) const;

        /**
         * Divides the multiplier into the steps which are not much greater than MAX_PALETTE_PERIOD_GAP.
         * @return the steps except for the last one. It is empty if the multiplier is small, or has no divisor
         */
        [[nodiscard]] static std::vector<uint32_t> createIntermediateSteps(uint32_t multiplier);

        /** How many times the longest period is longer than the shortest period. All periods divide it. */
        [[nodiscard]] double calcTotalMultiplier() const;

        /**
         * The number of the levels and their powers, including the ignored ones of createLayers(). The intermediate ones
         * are not included.
         */
        [[nodiscard]] size_t countLayers() const;

        /** Whether the strength of the layers depends on the range of the iterations. */
        [[nodiscard]] bool isFadeRequired() const { return fadeHighLevels && calcTotalMultiplier() > 1; }

        /**
         * Whether the strength of the layers is determined for each pixel by the gradient of the iterations. The rank
         * already divides the colors into the pixels, so it uses the same strength for all pixels.
         */
        [[nodiscard]] bool isFadedByPixel() const { return isFadeRequired() && !isEqualized(); }
    };

    inline glm::vec4 ShdPaletteSettings::getMidColor(const float rat) const {
        const float ratio = std::fmod(rat / iterationInterval + offsetRatio, 1.0f);
        const float i = ratio * static_cast<float>(colors.size());
        const auto i0 = static_cast<int>(i);
        const auto i1 = i0 + 1;

        const glm::vec4 &c1 = colors[i0 % colors.size()];
        const glm::vec4 &c2 = colors[i1 % colors.size()];
        const float rd = std::fmod(i, 1.0f);
        return glm::vec4{
            std::lerp(c1.r, c2.r, rd),
            std::lerp(c1.g, c2.g, rd),
            std::lerp(c1.b, c2.b, rd),
            std::lerp(c1.a, c2.a, rd)
        };
    }

    inline size_t ShdPaletteSettings::getLevelColorCount(const size_t level) const {
        const size_t end = level + 1 < levels.size() ? levels[level + 1].colorOffset : colors.size();
        return end - levels[level].colorOffset;
    }

    inline std::span<const glm::vec4> ShdPaletteSettings::getLevelColors(const size_t level) const {
        return std::span(colors).subspan(levels[level].colorOffset, getLevelColorCount(level));
    }

    inline glm::vec4 ShdPaletteSettings::calcAverageColor(const size_t level) const {
        const auto levelColors = getLevelColors(level);
        glm::dvec4 sum(0);
        for (const glm::vec4 &color: levelColors) {
            sum += glm::dvec4(glm::dvec3(color) * static_cast<double>(color.a), color.a);
        }
        return sum.a > 0 ? glm::vec4(glm::dvec3(sum) / sum.a, sum.a / static_cast<double>(levelColors.size()))
                         : glm::vec4(0);
    }

    inline void ShdPaletteSettings::setLevelColors(const size_t level, const std::span<const glm::vec4> newColors) {
        const size_t count = getLevelColorCount(level);
        const auto begin = colors.begin() + levels[level].colorOffset;
        // the given colors can be a part of the current colors
        const std::vector copied(newColors.begin(), newColors.end());
        colors.insert(colors.erase(begin, begin + static_cast<std::ptrdiff_t>(count)), copied.begin(), copied.end());
        for (size_t i = level + 1; i < levels.size(); ++i) {
            levels[i].colorOffset = static_cast<uint32_t>(levels[i].colorOffset + copied.size() - count);
        }
    }

    inline void ShdPaletteSettings::insertLevel(const size_t index, ShdPaletteLevel level,
                                                const std::span<const glm::vec4> newColors) {
        level.colorOffset = static_cast<uint32_t>(index < levels.size() ? levels[index].colorOffset : colors.size());
        levels.insert(levels.begin() + static_cast<std::ptrdiff_t>(index), std::move(level));
        setLevelColors(index, newColors);
    }

    inline void ShdPaletteSettings::removeLevel(const size_t index) {
        assert(levels.size() > 1);
        setLevelColors(index, {});
        levels.erase(levels.begin() + static_cast<std::ptrdiff_t>(index));
    }

    inline std::vector<ShdPaletteLayer> ShdPaletteSettings::createLayers() const {
        std::vector<ShdPaletteLayer> layers = createLayers(0);
        if (!fadeHighLevels || isEqualized())
            return layers;
        // The intermediate layers are more useful than the longest powers of the highest level, but no level must be ignored
        // because of them. So fills all gaps if it is possible, or only the shorter ones.
        for (const size_t maxIntermediates: {static_cast<size_t>(Constants::Fractal::MAX_PALETTE_LAYERS),
                                             Constants::Fractal::MAX_PALETTE_LAYERS - layers.size()}) {
            std::vector<ShdPaletteLayer> filled = createLayers(maxIntermediates);
            if (filled.back().level == layers.back().level)
                return filled;
        }
        return layers;
    }

    inline std::vector<ShdPaletteLayer> ShdPaletteSettings::createLayers(size_t maxIntermediates) const {
        std::vector<ShdPaletteLayer> layers;
        double groupBegin = 1; // the shortest period of the current group
        const auto appendLayer = [&](const size_t i, const uint32_t multiplier, const bool intermediate) {
            const double period = layers.empty() ? 1 : layers.back().period * std::max(multiplier, 1u);
            uint32_t group = layers.empty() ? 0 : layers.back().group;
            if (period > groupBegin * Constants::Fractal::MAX_PALETTE_GROUP_RANGE) {
                ++group;
                groupBegin = period;
            }
            if (layers.size() == Constants::Fractal::MAX_PALETTE_LAYERS ||
                group == Constants::Fractal::MAX_PALETTE_GROUPS)
                return false;
            const ShdPaletteLevel &level = levels[i];
            layers.push_back({.level = static_cast<uint32_t>(i),
                              .group = group,
                              .colorOffset = level.colorOffset,
                              .colorCount = static_cast<uint32_t>(getLevelColorCount(i)),
                              .opacity = intermediate ? 0 : level.opacity,
                              .animationRatio = level.animationRatio,
                              .logPeriod = static_cast<float>(std::log10(period)),
                              .intermediate = intermediate ? 1u : 0u,
                              .period = period});
            return true;
        };
        const auto append = [&](const size_t i, const uint32_t multiplier) {
            uint32_t remained = multiplier;
            if (!layers.empty() && maxIntermediates > 0) {
                const uint32_t lowerLevel = layers.back().level;
                std::vector<uint32_t> steps = createIntermediateSteps(multiplier);
                steps.resize(std::min(steps.size(), maxIntermediates));
                maxIntermediates -= steps.size();
                for (const uint32_t step: steps) {
                    if (!appendLayer(lowerLevel, step, true))
                        return false;
                    remained /= step;
                }
            }
            return appendLayer(i, remained, false);
        };
        bool available = true;
        for (size_t i = 0; i < levels.size() && available; ++i) {
            available = append(i, levels[i].periodMultiplier);
            for (uint32_t p = 0; p < levels[i].getPowerCount() && available; ++p) {
                available = append(i, levels[i].powerBase);
            }
        }

        // the table was full, so there is no higher level above the gap
        while (layers.back().intermediate == 1) {
            layers.pop_back();
        }

        for (size_t i = layers.size(); i-- > 0;) {
            ShdPaletteLayer &layer = layers[i];
            const bool longest = i + 1 == layers.size() || layers[i + 1].group != layer.group;
            layer.groupLength = longest ? iterationInterval * layer.period : layers[i + 1].groupLength;
            // the offset is the ratio of the longest period
            layer.offset = std::fmod(offsetRatio * (layers.back().period / layer.period), 1) +
                           levels[layer.level].offsetRatio;
        }
        // there is nothing to be mixed below the lowest level
        layers.front().opacity = 1;
        return layers;
    }

    inline std::vector<uint32_t> ShdPaletteSettings::createIntermediateSteps(uint32_t multiplier) {
        constexpr uint32_t GAP = Constants::Fractal::MAX_PALETTE_PERIOD_GAP;
        constexpr uint32_t MAX_STEP = GAP * 4;
        std::vector<uint32_t> steps;
        uint32_t step = GAP;
        while (multiplier > GAP && step > 1) {
            // the logarithms of the steps are the same if it is possible
            const double count = std::ceil(std::log(multiplier) / std::log(GAP) - 1e-9);
            const double target = std::pow(multiplier, 1 / count);
            const auto distance = [target](const uint32_t v) { return std::abs(std::log(v / target)); };
            step = 1;
            for (uint32_t i = 2; i <= std::min(MAX_STEP, multiplier - 1); ++i) {
                // the periods must be divisors of the longest one
                if (multiplier % i == 0 && (step == 1 || distance(i) < distance(step)))
                    step = i;
            }
            if (step > 1) {
                steps.push_back(step);
                multiplier /= step;
            }
        }
        return steps;
    }

    inline double ShdPaletteSettings::calcTotalMultiplier() const { return createLayers().back().period; }

    inline size_t ShdPaletteSettings::countLayers() const {
        size_t result = levels.size();
        for (const ShdPaletteLevel &level: levels) {
            result += level.getPowerCount();
        }
        return result;
    }
}
