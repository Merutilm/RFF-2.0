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
        // The levels are repeated infinitely with the longer periods. See isLooped()
        bool loopLevels = false;

        // How many times the period is repeated in the height of the image, by the gradient of the pixel. The longer period
        // appears from visibleBegin, and it has its opacity from visibleEnd. The shorter ones are hidden from hiddenBegin,
        // and they are completely hidden from hiddenEnd. Used if isFadedByPixel() is true
        float visibleBegin = 2;
        float visibleEnd = 20;
        float hiddenBegin = 20;
        float hiddenEnd = 200;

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
         * layers.
         */
        [[nodiscard]] std::vector<ShdPaletteLayer> createLayers() const;

        /** How many times the longest period is longer than the shortest period. All periods divide it. */
        [[nodiscard]] double calcTotalMultiplier() const;

        /** The number of the levels and their powers, including the ignored ones of createLayers(). */
        [[nodiscard]] size_t countLayers() const;

        /** Whether the period of any level or power is longer than the lowest level. */
        [[nodiscard]] bool hasLongerPeriod() const;

        /**
         * Whether the levels are repeated from the lowest one after the highest one. The automatic interval already fits
         * the levels to the image, so they are not repeated.
         */
        [[nodiscard]] bool isLooped() const {
            return loopLevels && isManualLinear() &&
                   (hasLongerPeriod() || levels.front().periodMultiplier > 1);
        }

        /**
         * Whether the strength of the layers depends on the range of the iterations. The level is almost a single color if
         * its period is much longer than the image, so it becomes transparent.
         */
        [[nodiscard]] bool isFadeRequired() const { return hasLongerPeriod() || isLooped(); }

        /**
         * Whether the strength of the layers is determined for each pixel by the gradient of the iterations. The rank
         * already divides the colors into the pixels, so it uses the same strength for all pixels.
         */
        [[nodiscard]] bool isFadedByPixel() const { return isFadeRequired() && !isEqualized(); }

        /**
         * Whether each pixel has only the remainder of the periods which are visible at the pixel, so the number of the
         * periods is not limited. See PaletteLayerIteration
         */
        [[nodiscard]] bool isPickedByPixel() const { return isFadedByPixel() && isManualLinear(); }

    private:
        [[nodiscard]] bool isManualLinear() const {
            return iterationColoring == ShdIterationColoringMethod::LINEAR && !autoInterval.use;
        }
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
        std::vector<ShdPaletteLayer> layers;
        const auto append = [&](const size_t i, const uint32_t multiplier) {
            const double period = layers.empty() ? 1 : layers.back().period * std::max(multiplier, 1u);
            if (layers.size() == Constants::Fractal::MAX_PALETTE_LAYERS)
                return false;
            if (!layers.empty())
                layers.back().nextMultiplier = std::max(multiplier, 1u);
            const ShdPaletteLevel &level = levels[i];
            layers.push_back({.level = static_cast<uint32_t>(i),
                              .colorOffset = level.colorOffset,
                              .colorCount = static_cast<uint32_t>(getLevelColorCount(i)),
                              .opacity = level.opacity,
                              .animationRatio = level.animationRatio,
                              .logPeriod = static_cast<float>(std::log10(period)),
                              .levelOffset = level.offsetRatio,
                              .period = period});
            return true;
        };
        bool available = true;
        for (size_t i = 0; i < levels.size() && available; ++i) {
            available = append(i, levels[i].periodMultiplier);
            for (uint32_t p = 0; p < levels[i].getPowerCount() && available; ++p) {
                available = append(i, levels[i].powerBase);
            }
        }
        if (isLooped())
            layers.back().nextMultiplier = levels.front().periodMultiplier;

        for (ShdPaletteLayer &layer: layers) {
            // the offset is the ratio of the longest period
            layer.shift = offsetRatio * (layers.back().period / layer.period);
        }
        return layers;
    }

    inline double ShdPaletteSettings::calcTotalMultiplier() const { return createLayers().back().period; }

    inline bool ShdPaletteSettings::hasLongerPeriod() const {
        return std::ranges::any_of(levels, [this](const ShdPaletteLevel &level) {
            return level.getPowerCount() > 0 || (&level != &levels.front() && level.periodMultiplier > 1);
        });
    }

    inline size_t ShdPaletteSettings::countLayers() const {
        size_t result = levels.size();
        for (const ShdPaletteLevel &level: levels) {
            result += level.getPowerCount();
        }
        return result;
    }
}
