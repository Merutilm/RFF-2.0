//
// Created by Merutilm on 7/14/26.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include "../RFF2.hpp"
namespace merutilm::rff2 {
    struct FnPreset {
        static void approximation(RFF2 &app, SettingsPanel &panel);
        static void compression(RFF2 &app, SettingsPanel &panel);
        static void synchronization(RFF2 &app, SettingsPanel &panel);
        static void display(RFF2 &app, SettingsPanel &panel);
        static void computeShader(RFF2 &app, SettingsPanel &panel);
        static void resolution(RFF2 &app, SettingsPanel &panel);
        /** The dropdown in the title of the card. The themes and the colors are displayed. */
        static void palette(RFF2 &app);
    };
} // namespace merutilm::rff2
