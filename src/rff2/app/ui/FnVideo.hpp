//
// Created by Merutilm on 2025-06-08.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include "../RFF2.hpp"

namespace merutilm::rff2 {
    struct FnVideo {
        static void dataSettings(RFF2 &app, SettingsPanel &panel);
        static void animationSettings(RFF2 &app, SettingsPanel &panel);
        static void exportSettings(RFF2 &app, SettingsPanel &panel);
        static void generateVidKeyframes(RFF2 &app, SettingsPanel &panel);
        static void exportZoomingVideo(RFF2 &app, SettingsPanel &panel);
    };
}
