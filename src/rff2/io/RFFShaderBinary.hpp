//
// Created by Merutilm on 9/27/26.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include "../settings/ShaderSettings.h"
#include "RFFBinary.hpp"

namespace merutilm::rff2 {
    struct RFFShaderBinary : RFFBinary {

        static const RFFShaderBinary DEFAULT;

        ShaderSettings shaderSettings;

        explicit RFFShaderBinary(ShaderSettings shaderSettings);

        [[nodiscard]] static RFFShaderBinary read(std::ifstream &in);
        static void readPaletteSettings(std::ifstream &in, ShdPaletteSettings &palette, uint32_t version);
        static void readPaletteLevels(std::ifstream &in, ShdPaletteSettings &palette, uint32_t version);
        static void readStripeSettings(std::ifstream &in, ShdStripeSettings &stripe, uint32_t version);
        static void readSurfaceSettings(std::ifstream &in, ShdSurfaceSettings &surface, uint32_t version);
        static void readColorSettings(std::ifstream &in, ShdColorSettings &color);
        static void readFogSettings(std::ifstream &in, ShdFogSettings &fog);
        static void readBloomSettings(std::ifstream &in, ShdBloomSettings &bloom, uint32_t version);
        static void readEdgeGlowSettings(std::ifstream &in, ShdEdgeGlowSettings &edgeGlow);
        static void readLightRaysSettings(std::ifstream &in, ShdLightRaysSettings &lightRays);
        static void readToneMappingSettings(std::ifstream &in, ShdToneMappingSettings &toneMapping);
        static void readNoiseReductionSettings(std::ifstream &in, ShdNoiseReductionSettings &noiseReduction);
        static void readFractal3DSettings(std::ifstream &in, ShdFractal3DSettings &fractal3d);
        static void readAutoIntervalSettings(std::ifstream &in, ShdAutoIntervalSettings &autoInterval);

        void write(std::ofstream &out) const;
        static void writePaletteLevels(std::ofstream &out, const ShdPaletteSettings &palette);
        static void writeAutoIntervalSettings(std::ofstream &out, const ShdAutoIntervalSettings &autoInterval);
    };
}
