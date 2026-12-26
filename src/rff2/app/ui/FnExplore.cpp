//
// Created by Merutilm on 2025-05-16.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#include "FnExplore.hpp"

#include <format>

#include <cassert>
#include "../../algorithm/MB2Locator.hpp"
#include "SettingsPanel.hpp"

namespace merutilm::rff2 {


    void FnExplore::recompute(RFF2 &app, const float width, const bool required) {
        ImGui::PushStyleColor(ImGuiCol_Button,
                              required ? Constants::UI::ACCENT_COLOR : ImGui::GetColorU32(ImGuiCol_Button));
        if (ImGui::Button(required ? "Apply Changes##action" : "Recompute##action", ImVec2(width, 0))) {
            app.getRequests().requestRecompute();
        }
        ImGui::PopStyleColor();
        if (required && ImGui::IsItemHovered())
            ImGui::SetTooltip("The settings of the fractal are changed. They are applied by the next calculation.");
    }

    void FnExplore::regenerateApprox(RFF2 &app, SettingsPanel &panel) {
        if (panel.button("Regenerate Approximation"))
            app.getRequests().requestRecompute(RecomputeMode::APPROX);
    }
    void FnExplore::reset(RFF2 &app) {
        if (ImGui::Button("Reset All"))
            ImGui::OpenPopup("Reset All Settings");
        if (!ImGui::BeginPopupModal("Reset All Settings", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
            return;

        ImGui::TextUnformatted("The location and all settings will be the default.\nThis cannot be undone.");
        ImGui::Spacing();
        if (ImGui::Button("Reset", ImVec2(140, 0))) {
            app.getRequests().requestDefaultSettings();
            app.getRequests().requestResize(app.rootWindowContext->getSwapchain().getSwapchainExtent());

            app.getRequests().requestShader();
            app.getRequests().requestRecompute();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Keep", ImVec2(140, 0)))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    void FnExplore::cancelRender(RFF2 &app, const float width) {
        ImGui::PushStyleColor(ImGuiCol_Button, Constants::UI::CANCEL_COLOR);
        if (ImGui::Button("Cancel##action", ImVec2(width, 0))) {
            app.getState().cancel();
        }
        ImGui::PopStyleColor();
    }
    void FnExplore::moveCursorToCenter(RFF2 &app, SettingsPanel &panel) {
        if (panel.checkbox("Auto Move Cursor", &app.getSettings().explore.autoMoveCursorToCenter) &&
            app.getSettings().explore.autoMoveCursorToCenter) {
            app.moveCursorToCenter();
        }
        panel.help("Moves the cursor to the center of the image after the location is changed.");
    }

    void FnExplore::reuseReference(RFF2 &app, SettingsPanel &panel) {
        panel.checkbox("Reuse Reference", &app.getSettings().fractal.reference.reuse);
        panel.help("Keeps the current reference while moving, so only the pixels are calculated.");
    }

    void FnExplore::moveToCenter(RFF2 &app, SettingsPanel &panel) {
        const auto renderData = app.getCurrentRenderData();
        auto &frt = app.getSettings().fractal;
        const bool disable = !renderData || !renderData->getReference() || frt.hnre.lockLocationForHNRELoop;
        if (disable)
            ImGui::BeginDisabled();
        if (!frt.reference.reuse && panel.button("Move To Center", ImVec2(-FLT_MIN, 0))) {
            assert(renderData->getReference());
            const int64_t exp10 = Perturbator::logZoomToExp10(frt.general.logZoom);
            frt.reference.center.set_exp10(exp10);
            fixed_point_complex::add(frt.reference.center, frt.reference.center,
                                     renderData->getReference()->hnreApproximateNucleusOffset(exp10));
            app.getRequests().requestRecompute();
        }
        if (disable)
            ImGui::EndDisabled();
    }


    void FnExplore::goToOriginalReference(RFF2 &app, SettingsPanel &panel) {

        const auto renderData = app.getCurrentRenderData();

        auto &frt = app.getSettings().fractal;

        const bool disable = !renderData || !renderData->getReference() || frt.hnre.lockLocationForHNRELoop;
        if (disable)
            ImGui::BeginDisabled();
        if (frt.reference.reuse && panel.button("Go to Original Reference", ImVec2(-FLT_MIN, 0))) {
            assert(renderData->getReference());
            frt.reference.center = renderData->getReference()->c;
            frt.general.logZoom = renderData->getReference()->generalSettings.logZoom;
            app.getRequests().requestRecompute(); // the render thread translates the reference
        }
        if (disable)
            ImGui::EndDisabled();
    }

    void FnExplore::locateCenteredReference(RFF2 &app, SettingsPanel &panel) {

        const auto data = app.getCurrentRenderData();
        Settings &settings = app.getSettings();

        const bool disable = !data || !data->getReference() || settings.fractal.hnre.lockLocationForHNRELoop;
        if (disable)
            ImGui::BeginDisabled();

        if (!settings.fractal.reference.reuse && panel.button("Locate Centered Reference", ImVec2(-FLT_MIN, 0))) {
            ParallelRenderState &state = app.getState();

            state.createThread([&app, &settings, s = settings] {
                const double startTime = app.rootWindowContext->getWindow()->getTime();

                MB2LocateResult locateResult;
                if (const RFFResult result = app.locateMinibrot(s, startTime, locateResult); result != RFFResults::SUCCESS) {
                    if (result != RFFResults::CANCELLED) {
                        vkh::logger::log_err("Failed to locate Minibrot! reason: {}", result.message);
                    }
                    return;
                }

                Settings matched = s;
                RFF2::matchSettingsBeforeCreatingRenderData(matched);
                FractalSettings &frt = matched.fractal;
                frt.reference.center = locateResult.center;
                frt.general.logZoom = locateResult.logZoom;
                const dex dcMax = app.calcDcMax(frt.general.logZoom, s.render.display.clarityMultiplier);
                const int64_t refExp10 = Perturbator::getExp10WithSettings(frt.reference, frt.general.logZoom);
                if (app.createAppropriateRenderData(s.render.computeShader.use, frt.general.logZoom, startTime,
                                                    frt, dcMax,
                                                    refExp10, // TODO change calcTotalLength to matching period
                                                    app.getCurrentRenderData()->getReference()->calcTotalLength()) == RFFResults::SUCCESS) {

                    settings.fractal.reference.reuse = true;
                    app.getRequests().requestRecompute();
                }
            });
        }
        if (disable)
            ImGui::EndDisabled();
    }

    void FnExplore::locateMinibrot(RFF2 &app, SettingsPanel &panel) {

        Settings &settings = app.getSettings();
        const auto data = app.getCurrentRenderData();
        const bool disabled = !data || !data->getReference() || settings.fractal.hnre.lockLocationForHNRELoop;
        if (disabled)
            ImGui::BeginDisabled();

        if (!settings.fractal.reference.reuse) {
            if (!panel.isSearching())
                ImGui::Spacing();

            panel.checkbox("Burst-locate", &settings.explore.locator.burst);
            panel.help("It significantly increases locate speed at the expense of stability.");

            if (panel.button("Locate Minibrot", ImVec2(-FLT_MIN, 0), true)) {

                app.getState().cancel();
                app.getState().createThread([&app, &settings, s = settings] {
                    const double startTime = app.rootWindowContext->getWindow()->getTime();

                    MB2LocateResult locateResult;

                    if (RFFResult result = app.locateMinibrot(s, startTime, locateResult);
                        result != RFFResults::SUCCESS) {
                        if (result != RFFResults::CANCELLED) {
                            vkh::logger::log_err("Failed to locate Minibrot! reason: {}", result.message);
                        }
                        vkh::logger::log("Locate Minibrot Cancelled.");
                        return;
                    }

                    settings.fractal.reference.center = locateResult.center;
                    settings.fractal.general.logZoom = locateResult.logZoom;
                    app.getRequests().requestRecompute();
                });
            }
        }
        if (disabled)
            ImGui::EndDisabled();
    }


    void FnExplore::minibrot(RFF2 &app, SettingsPanel &panel) {
        if (!panel.beginCard("Minibrot"))
            return;
        reuseReference(app, panel);
        moveCursorToCenter(app, panel);
        locateMinibrot(app, panel);
        moveToCenter(app, panel);
        goToOriginalReference(app, panel);
        locateCenteredReference(app, panel);
        panel.endCard();
    }
} // namespace merutilm::rff2
