//
// Created by Merutilm on 2025-05-14.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include "../RFF2.hpp"

namespace merutilm::rff2 {
    class RFF2;
    struct FnRender {
        static void setResolutionProperties(RFF2 &app, SettingsPanel &panel);
        static void setRenderProperties(RFF2 &app, SettingsPanel &panel);
        static void setComputeShader(RFF2 &app, SettingsPanel &panel);
    };
}
