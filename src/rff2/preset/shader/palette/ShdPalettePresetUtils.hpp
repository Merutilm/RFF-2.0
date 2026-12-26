//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <cstdint>
#include <vector>

#include "../../../util/PaletteGenerator.hpp"

/** Used by the themes to define their palettes. */
namespace merutilm::rff2::ShdPalettePresetUtils {
    inline ShdPaletteGradient createGradient(std::vector<ShdGradientKey> keys,
                                             const ShdGradientColorSpace colorSpace = ShdGradientColorSpace::OKLAB) {
        return {.keys = std::move(keys), .colorSpace = colorSpace};
    }

    /**
     * The colors are evenly spaced.
     * @param colors 0xRRGGBB
     */
    inline ShdPaletteGradient
    createEvenGradient(const std::vector<uint32_t> &colors,
                       const ShdGradientInterpolation interpolation = ShdGradientInterpolation::LINEAR) {
        std::vector<ShdGradientKey> keys(colors.size());
        for (size_t i = 0; i < keys.size(); ++i) {
            keys[i] = {.position = static_cast<float>(i) / static_cast<float>(keys.size()),
                       .color = ColorUtils::fromHex(colors[i]),
                       .interpolation = interpolation};
        }
        return createGradient(std::move(keys));
    }

    /**
     * Generates the colors of all levels.
     * @param cycles how many times the lowest level is repeated in the image, if the automatic interval is used
     */
    inline ShdPaletteSettings createPalette(const std::vector<ShdPaletteLevel> &levels, const float iterationInterval,
                                            const double cycles) {
        ShdPaletteSettings p = {};
        p.levels = levels;
        for (ShdPaletteLevel &level: p.levels) {
            const auto colors = PaletteGenerator::createColors(level);
            level.colorOffset = static_cast<uint32_t>(p.colors.size());
            p.colors.insert(p.colors.end(), colors.begin(), colors.end());
        }
        p.iterationInterval = iterationInterval;
        p.autoIntervalCycles = cycles;
        p.interiorColor = glm::vec4{0, 0, 0, 1};
        p.iterationColoring = ShdIterationColoringMethod::LINEAR;
        p.singleIterationColoring = ShdPalSingleIterationColoringMethod::NORMAL;
        return p;
    }
} // namespace merutilm::rff2::ShdPalettePresetUtils
