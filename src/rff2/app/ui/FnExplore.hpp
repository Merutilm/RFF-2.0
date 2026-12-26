//
// Created by Merutilm on 2025-05-16.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include "../RFF2.hpp"


namespace merutilm::rff2 {

    struct FnExplore {
        /** The card which contains the methods below about the minibrot. */
        static void minibrot(RFF2 &app, SettingsPanel &panel);
        /** @param required whether the settings of the fractal are changed after the last calculation */
        static void recompute(RFF2 &app, float width, bool required);
        static void regenerateApprox(RFF2 &app, SettingsPanel &panel);
        static void reset(RFF2 &app);
        static void cancelRender(RFF2 &app, float width);
        static void moveCursorToCenter(RFF2 &app, SettingsPanel &panel);
        static void moveToCenter(RFF2 &app, SettingsPanel &panel);
        static void reuseReference(RFF2 &app, SettingsPanel &panel);
        static void goToOriginalReference(RFF2 &app, SettingsPanel &panel);
        static void locateCenteredReference(RFF2 &app, SettingsPanel &panel);
        static void locateMinibrot(RFF2 &app, SettingsPanel &panel);
    };
} // namespace merutilm::rff2
