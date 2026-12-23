//
// Created by Merutilm on 2025-05-16.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include "RFF2.hpp"

namespace merutilm::rff2 {
    struct FnShader {
        static void palette(RFF2 &app);
        static void stripe(RFF2 &app);
        static void surface(RFF2 &app);
        static void color(RFF2 &app);
        static void fog(RFF2 &app);
        static void bloom(RFF2 &app);
        static void noiseReduction(RFF2 &app);
#ifdef USE_EXPERIMENTAL_3D
        static void fractal3D(RFF2 &app);
#endif

    private:
        static void autoIntervalUsage(RFF2 &app, ShdAutoIntervalSettings &autoInterval, const char *label,
                                      const char *description);
        static void autoIntervalCycles(RFF2 &app, const char *label, double &cycles);
        static void autoIntervalLimits(
                RFF2 &app, ShdAutoIntervalSettings &autoInterval,
                const char *minDescription = "Sets the log scale of the minimum interval.",
                const char *maxDescription = "Sets the log scale of the maximum interval.\n"
                                             "Decrease this if a few pixels near the minibrot make the image almost "
                                             "monochrome or flat.");
        static void autoIntervalCurrent(const RFF2 &app, const char *label, ModularChannel channel);
    };
} // namespace merutilm::rff2
