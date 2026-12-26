//
// Created by Merutilm on 2025-05-14.
// Modified by Claude Opus 5.6 on 2026-12-24.
//

#include "FnFile.hpp"

#include "../../constants/Constants.hpp"
#include "../IOUtilities.h"
#include "../RFF2.hpp"
#include "SettingsPanel.hpp"
#include "imgui.h"

namespace merutilm::rff2 {


    void FnFile::saveShader(RFF2 &app, SettingsPanel &panel, const float width) {

        if (panel.button("Save Shader", ImVec2(width, 0))) {
            const auto path = IOUtilities::ioFileDialog(Constants::File::DESC_SHADER, IOUtilities::SAVE_FILE,
                        Constants::File::EXT_SHADER);
            if (path == nullptr) {
                return;
            }
            app.saveCurrentShader(*path);
        }
    }
    void FnFile::saveMap(RFF2 &app, SettingsPanel &panel, const float width) {
        const auto data = app.getCurrentRenderData();
        ImGui::BeginDisabled(!data || app.getSettings().fractal.hnre.lockLocationForHNRELoop);
        const bool clicked = panel.button("Save Map", ImVec2(width, 0));
        ImGui::EndDisabled();
        if (clicked) {
            const auto path = IOUtilities::ioFileDialog(Constants::File::DESC_DYNAMIC_MAP, IOUtilities::SAVE_FILE,
                                                        Constants::File::EXT_DYNAMIC_MAP);
            if (path == nullptr) {
                return;
            }
            RFFBinary::exportFile(app.generateMap(*data), *path);
        }
    }
    void FnFile::saveImage(RFF2 &app, SettingsPanel &panel, const float width) {
        if (panel.button("Save Image", ImVec2(width, 0))) {
            app.getRequests().requestCreateImage();
        }
    }
    void FnFile::saveLocation(RFF2 &app, SettingsPanel &panel, const float width) {

        // the zoom of the loop is not available as the location
        ImGui::BeginDisabled(app.getSettings().fractal.hnre.lockLocationForHNRELoop);
        const bool clicked = panel.button("Save Location", ImVec2(width, 0));
        ImGui::EndDisabled();
        if (clicked) {
            const auto path = IOUtilities::ioFileDialog(Constants::File::DESC_LOCATION, IOUtilities::SAVE_FILE,
                   Constants::File::EXT_LOCATION);
            if (path == nullptr) {
                return;
            }
            RFF2::saveCurrentLocation(*path, app.getSettings().fractal);
        }
    }
    void FnFile::loadShader(RFF2 &app, SettingsPanel &panel, const float width) {

        if (panel.button("Load Shader", ImVec2(width, 0))) {
            const auto path = IOUtilities::ioFileDialog(Constants::File::DESC_SHADER, IOUtilities::OPEN_FILE,
                        Constants::File::EXT_SHADER);
            if (path == nullptr) {
                return;
            }
            app.loadShader(*path);
        }
    }
    void FnFile::loadMap(RFF2 &app, SettingsPanel &panel, const float width) {

        if (panel.button("Load Map", ImVec2(width, 0))) {
            const auto path = IOUtilities::ioFileDialog(Constants::File::DESC_DYNAMIC_MAP, IOUtilities::OPEN_FILE,
                        Constants::File::EXT_DYNAMIC_MAP);
            if (path == nullptr) {
                return;
            }
            app.overwriteMatrixFromMap(RFFBinary::importFile<RFFDynamicMapBinary>(*path));
        }
    }

    void FnFile::loadLocation(RFF2 &app, SettingsPanel &panel, const float width) {


        if (panel.button("Load Location", ImVec2(width, 0))) {
            const auto path = IOUtilities::ioFileDialog(Constants::File::DESC_LOCATION, IOUtilities::OPEN_FILE,
                   Constants::File::EXT_LOCATION);
            if (path == nullptr) {
                return;
            }
            app.loadLocation(*path);
        }
    }
    void FnFile::autoSaveBackup(RFF2 &app, SettingsPanel &panel) {
        panel.checkbox("Auto Save Backup", &app.getSettings().file.autoSaveBackup);
        panel.help("Automatically saves the backup for each calculation");
    }

    void FnFile::files(RFF2 &app, SettingsPanel &panel) {
        const auto half = [] { return (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2; };
        const auto sameLine = [&panel] {
            if (!panel.isSearching())
                ImGui::SameLine();
        };

        if (panel.beginCard("Location")) {
            saveLocation(app, panel, half());
            sameLine();
            loadLocation(app, panel, -FLT_MIN);
            panel.endCard();
        }
        if (panel.beginCard("Shader")) {
            saveShader(app, panel, half());
            sameLine();
            loadShader(app, panel, -FLT_MIN);
            panel.endCard();
        }
        if (panel.beginCard("Map")) {
            saveMap(app, panel, half());
            sameLine();
            loadMap(app, panel, -FLT_MIN);
            panel.endCard();
        }
        if (panel.beginCard("Image & Backup")) {
            saveImage(app, panel, -FLT_MIN);
            autoSaveBackup(app, panel);
            panel.endCard();
        }
    }
} // namespace merutilm::rff2
