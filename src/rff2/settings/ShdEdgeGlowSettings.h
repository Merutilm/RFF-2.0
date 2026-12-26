//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <glm/glm.hpp>

#include "ShdAutoIntervalSettings.h"

namespace merutilm::rff2 {
    /** The boundaries where the iteration is changed steeply are brightened. The default value is not visible. */
    struct ShdEdgeGlowSettings {
        float strength = 0;
        float depth = 300;
        float sharpness = 2;
        glm::vec3 color = {1, 1, 1};

        // Same as ShdSurfaceSettings, but it is independent of the surface. It is used by default, because almost the whole
        // image is steep without it if the zoom is deep.
        ShdAutoIntervalSettings autoInterval{.use = true};

        [[nodiscard]] bool isUsed() const { return strength > 0 && depth != 0; }
    };
} // namespace merutilm::rff2
