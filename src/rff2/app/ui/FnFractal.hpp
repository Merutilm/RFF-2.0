//
// Created by Merutilm on 2025-05-14.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include "../RFF2.hpp"


namespace merutilm::rff2 {
    struct FnFractal {
        /** The card of the coordinate and the zoom. */
        static void location(RFF2 &app, SettingsPanel &panel);
        static void reference(RFF2 &app, SettingsPanel &panel);
        static void iterations(RFF2 &app, SettingsPanel &panel);
        static void mpa(RFF2 &app, SettingsPanel &panel);

        static void automaticIterations(RFF2 &app, SettingsPanel &panel);
        static void absoluteIterationMode(RFF2 &app, SettingsPanel &panel);
        static void hnre(RFF2 &app, SettingsPanel &panel);
    };
} // namespace merutilm::rff2
