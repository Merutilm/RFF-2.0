//
// Modified by Claude Opus 5.6 on 2026-12-26.
//
#pragma once
#include "ShdBloomSettings.h"
#include "ShdColorSettings.h"
#include "ShdEdgeGlowSettings.h"
#include "ShdFogSettings.h"
#include "ShdFractal3DSettings.hpp"
#include "ShdLightRaysSettings.h"
#include "ShdNoiseReductionSettings.hpp"
#include "ShdPaletteSettings.h"
#include "ShdStripeSettings.h"
#include "ShdSurfaceSettings.h"
#include "ShdToneMappingSettings.h"


namespace merutilm::rff2 {
    struct ShaderSettings {
        ShdPaletteSettings palette;
        ShdStripeSettings stripe;
        ShdSurfaceSettings surface;
        ShdEdgeGlowSettings edgeGlow;
        ShdColorSettings color;
        ShdFogSettings fog;
        ShdBloomSettings bloom;
        ShdLightRaysSettings lightRays;
        ShdToneMappingSettings toneMapping;
        ShdNoiseReductionSettings noiseReduction;
        ShdFractal3DSettings fractal3D;

        /** Whether the difference of the adjacent iterations is required. */
        [[nodiscard]] bool isGradientUsed() const {
            return surface.depth != 0 || edgeGlow.isUsed() || stripe.stripeType == ShdStripeType::CONTOUR ||
                   palette.isFadedByPixel();
        }
    };
}
