//
// Modified by Claude Opus 5.6 on 2026-12-23.
//
#pragma once
#include <glm/glm.hpp>
#include <vector>
#include "ShdAutoIntervalSettings.h"
#include "ShdIterationColoringMethod.hpp"
#include "ShdPalSingleIterationColoringMethod.h"


namespace merutilm::rff2 {
    struct ShdPaletteSettings {
        std::vector<glm::vec4> colors;
        glm::vec4 interiorColor;
        ShdIterationColoringMethod iterationColoring;
        ShdPalSingleIterationColoringMethod singleIterationColoring;
        float iterationInterval;
        float offsetRatio;
        float animationSpeed;

        ShdAutoIntervalSettings autoInterval = {}; // replaces iterationInterval
        double autoIntervalCycles = 1; // how many times the palette is repeated from the minimum to the maximum

        // the color is determined by the rank of the iteration, instead of the interval. Available if autoInterval is used
        bool equalize = true;
        // ratio of the lowest and the highest pixels which are ignored by autoInterval, 0 to 0.49
        float trimRatio = Constants::Fractal::DEFAULT_PALETTE_TRIM_RATIO;

        [[nodiscard]] bool isEqualized() const { return autoInterval.use && equalize; }

        [[nodiscard]] glm::vec4 getMidColor(float rat) const;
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
}
