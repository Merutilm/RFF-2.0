//
// Created by Merutilm on 2025-05-14.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once

namespace merutilm::rff2 {
    class RFF2;
    class SettingsPanel;

    struct FnFile {
        /** All cards of the file page. */
        static void files(RFF2 &app, SettingsPanel &panel);
        static void saveShader(RFF2 &app, SettingsPanel &panel, float width);
        static void saveMap(RFF2 &app, SettingsPanel &panel, float width);
        static void saveImage(RFF2 &app, SettingsPanel &panel, float width);
        static void saveLocation(RFF2 &app, SettingsPanel &panel, float width);
        static void loadShader(RFF2 &app, SettingsPanel &panel, float width);
        static void loadMap(RFF2 &app, SettingsPanel &panel, float width);
        static void loadLocation(RFF2 &app, SettingsPanel &panel, float width);
        static void autoSaveBackup(RFF2 &app, SettingsPanel &panel);
    };
}
