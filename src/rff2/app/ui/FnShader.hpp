//
// Created by Merutilm on 2025-05-16.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include "../RFF2.hpp"

namespace merutilm::rff2 {
    struct FnShader {
        static void palette(RFF2 &app, SettingsPanel &panel);
        static void stripe(RFF2 &app, SettingsPanel &panel);
        static void surface(RFF2 &app, SettingsPanel &panel);
        static void edgeGlow(RFF2 &app, SettingsPanel &panel);
        static void color(RFF2 &app, SettingsPanel &panel);
        static void fog(RFF2 &app, SettingsPanel &panel);
        static void bloom(RFF2 &app, SettingsPanel &panel);
        static void lightRays(RFF2 &app, SettingsPanel &panel);
        static void toneMapping(RFF2 &app, SettingsPanel &panel);
        static void noiseReduction(RFF2 &app, SettingsPanel &panel);
#ifdef USE_EXPERIMENTAL_3D
        static void fractal3D(RFF2 &app, SettingsPanel &panel);
#endif

    private:
        /** The list of the levels. Adds, removes and moves the levels. */
        static void paletteLevels(RFF2 &app, SettingsPanel &panel, size_t &selected);
        /** The settings and the colors of the single level. */
        static void paletteLevel(RFF2 &app, SettingsPanel &panel, size_t index);

        // these methods return true if the shader has to be updated
        /** @param maxCount the maximum number of the powers, 0 if there are no layers for them */
        static bool palettePowers(SettingsPanel &panel, ShdPaletteLevel &level, uint32_t maxCount);
        /** Loads the colors of the preset to the level. The other levels and the period are not changed. */
        static bool paletteLevelPreset(SettingsPanel &panel, ShdPaletteSettings &palette, size_t level);
        static bool paletteGradient(SettingsPanel &panel, ShdPaletteSettings &palette, size_t level);
        static bool paletteRandomPopup(SettingsPanel &panel, std::vector<ShdGradientKey> &keys);
        static bool paletteWave(SettingsPanel &panel, ShdPaletteSettings &palette, size_t level);
        static bool paletteConversion(SettingsPanel &panel, ShdPaletteSettings &palette, size_t level);

        static void paletteColorList(RFF2 &app, SettingsPanel &panel, size_t level);
        /** The keys are reversed, including the interpolation between them. */
        static void reverseKeys(std::vector<ShdGradientKey> &keys);
        /** Generates the colors from the gradient or the wave. */
        static void regenerateColors(ShdPaletteSettings &palette, size_t level);

        static void autoIntervalUsage(RFF2 &app, SettingsPanel &panel, ShdAutoIntervalSettings &autoInterval, const char *label,
                                      const char *description);
        static void autoIntervalCycles(RFF2 &app, SettingsPanel &panel, const char *label, double &cycles);
        static void autoIntervalLimits(
                RFF2 &app, SettingsPanel &panel, ShdAutoIntervalSettings &autoInterval,
                const char *minDescription = "Sets the log scale of the minimum interval.",
                const char *maxDescription = "Sets the log scale of the maximum interval.\n"
                                             "Decrease this if a few pixels near the minibrot make the image almost "
                                             "monochrome or flat.");
        static void autoIntervalCurrent(const RFF2 &app, SettingsPanel &panel, const char *label, ModularChannel channel);
    };
} // namespace merutilm::rff2
