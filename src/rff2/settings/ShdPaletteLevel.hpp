//
// Created by Claude Opus 5.6 on 2026-12-24.
//

#pragma once
#include <cstdint>
#include <glm/glm.hpp>
#include <vector>

namespace merutilm::rff2 {
    /** What the colors of the level are generated from. */
    enum class ShdPaletteColorSource : uint32_t { COLOR_LIST, GRADIENT, WAVE };

    enum class ShdGradientInterpolation : uint32_t { LINEAR, SMOOTH, STEP };

    enum class ShdGradientColorSpace : uint32_t { SRGB, OKLAB, HSV };

    struct ShdGradientKey {
        float position = 0; // 0 to 1
        glm::vec4 color = {1, 1, 1, 1};
        ShdGradientInterpolation interpolation = ShdGradientInterpolation::LINEAR; // until the next key
    };

    /** The last key is connected to the first key, so the palette is seamless. */
    struct ShdPaletteGradient {
        std::vector<ShdGradientKey> keys; // sorted by the position
        ShdGradientColorSpace colorSpace = ShdGradientColorSpace::OKLAB;
    };

    /** center + amplitude * sin(2 * PI * (frequency * position + phase)), for each channel. */
    struct ShdPaletteWave {
        glm::vec3 center = {0.5f, 0.5f, 0.5f};
        glm::vec3 amplitude = {0.5f, 0.5f, 0.5f};
        glm::ivec3 frequency = {1, 1, 1}; // the palette is not seamless if it is not an integer
        glm::vec3 phase = {0, 0.1f, 0.2f};
    };

    /** The palette which has its own period. The colors are stored in ShdPaletteSettings::colors. */
    struct ShdPaletteLevel {
        uint32_t colorOffset = 0; // the first color. It is available until the offset of the next level
        // The period is this times the longest period of the lower levels. If it is the lowest level, this is used only
        // when the levels are looped, and the longest period of the highest level is multiplied.
        uint32_t periodMultiplier = 1;

        // The same colors are repeated again with the period multiplied by powerBase^1, powerBase^2, ...
        uint32_t powerBase = 10;
        uint32_t powerCount = 0; // the number of the powers, 0 if it is not used

        // the level is mixed with the lower levels, so they are used only by the powers if it is the lowest
        float opacity = 1;
        float offsetRatio = 0;
        float animationRatio = 1; // 0 if it is not animated, negative if it is reversed

        ShdPaletteColorSource source = ShdPaletteColorSource::COLOR_LIST;
        ShdPaletteGradient gradient;
        ShdPaletteWave wave;

        /** The period is not changed by the powers of 1. */
        [[nodiscard]] uint32_t getPowerCount() const { return powerBase > 1 ? powerCount : 0; }
    };

    /**
     * The level, or its single power. The shader has the array of this, so the order and the alignment are the same.
     */
    struct ShdPaletteLayer {
        uint32_t level;
        uint32_t colorOffset;
        uint32_t colorCount;
        float opacity;
        float animationRatio;
        float logPeriod; // log10 of the period
        uint32_t nextMultiplier = 1; // how many times the period of the next layer is longer than this
        float levelOffset = 0; // the position of the first iteration by the offset of the level
        double period; // how many times it is longer than the period of the lowest level
        double shift = 0; // the position of the first iteration by the offset of the whole palette
        alignas(16) glm::vec4 averageColor = {}; // set only for the shader. See ShdPaletteSettings::calcAverageColor()
    };
} // namespace merutilm::rff2
