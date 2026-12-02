//
// Created by Merutilm on 2025-05-16.
//

#include "FnExplore.hpp"

#include <format>

#include <cassert>
#include "../algorithm/MB2Locator.hpp"
#include "../util/ImGuiUtils.hpp"

namespace merutilm::rff2 {


    void FnExplore::recompute(RFF2 &app) {
        if (ImGui::Button("Recompute", ImVec2(-FLT_MIN, 0))) {
            return app.getRequests().requestRecompute();
        }
    }
    void FnExplore::regenerateApprox(RFF2 &app) {
        if (ImGui::Button("Regenerate Approximation", ImVec2(-FLT_MIN, 0))) {
            return app.getRequests().requestRecompute(RecomputeMode::APPROX);
        }
    }
    void FnExplore::reset(RFF2 &app) {

        if (ImGui::Button("Reset", ImVec2(-FLT_MIN, 0))) {
            app.getRequests().requestDefaultSettings();
            app.getRequests().requestResize(app.rootWindowContext->getSwapchain().getSwapchainExtent());

            app.getRequests().requestShader();
            app.getRequests().requestRecompute();
        }
    }
    void FnExplore::cancelRender(RFF2 &app) {
        if (ImGui::Button("Cancel", ImVec2(-FLT_MIN, 0))) {
            app.getState().cancel();
        }
    }
    void FnExplore::moveCursorToCenter(RFF2 &app) {
        if (ImGui::Checkbox("Auto Move Cursor To Center", &app.getSettings().explore.autoMoveCursorToCenter) &&
            app.getSettings().explore.autoMoveCursorToCenter) {
            app.moveCursorToCenter();
        }
    }

    void FnExplore::reuseReference(RFF2 &app) {
        auto &frt = app.getSettings().fractal;
        ImGui::Checkbox("Reuse Reference", &frt.reference.reuse);
    }

    void FnExplore::moveToCenter(RFF2 &app) {
        const MB2RenderDataBase *renderData = app.getCurrentRenderData();
        auto &frt = app.getSettings().fractal;
        const bool disable = !renderData || !renderData->getReference();
        if (disable)
            ImGui::BeginDisabled();
        if (!frt.reference.reuse && ImGui::Button("Move To Center", ImVec2(-FLT_MIN, 0))) {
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


    void FnExplore::goToOriginalReference(RFF2 &app) {

        MB2RenderDataBase *renderData = app.getCurrentRenderData();

        auto &frt = app.getSettings().fractal;

        const bool disable = !renderData || !renderData->getReference();
        if (disable)
            ImGui::BeginDisabled();
        if (frt.reference.reuse && ImGui::Button("Go to Original Reference", ImVec2(-FLT_MIN, 0))) {
            assert(renderData->getReference());
            frt.reference.center = renderData->getReference()->c;
            frt.general.logZoom = renderData->getReference()->generalSettings.logZoom;
            if (renderData->translate(frt.general.logZoom, app.getSettings().fractal.perturbation,
                                      frt.reference.center) == RFFResult::SUCCESS) {
                app.getRequests().requestRecompute();
            } else {
                vkh::logger::log_err("Please do not try to use incomplete Reference.");
            }
        }
        if (disable)
            ImGui::EndDisabled();
    }

    void FnExplore::locateCenteredReference(RFF2 &app) {

        auto data = app.getCurrentRenderData();
        Settings &settings = app.getSettings();

        const bool disable = !data || !data->getReference();
        if (disable)
            ImGui::BeginDisabled();

        if (!settings.fractal.reference.reuse && ImGui::Button("Locate Centered Reference", ImVec2(-FLT_MIN, 0))) {
            ParallelRenderState &state = app.getState();

            state.createThread([&app, data, &settings] {
                const double startTime = app.rootWindowContext->getWindow()->getTime();
                if (data->getReference()->hnreCount() > 1) {
                    Utilities::updateNotice("\"Locate Minibrot\" feature in HNRE reference");
                    return;
                }

                MB2LocateResult locateResult;
                const RFFResult result =
                        MB2Locator(app.getState(), data->getReference()->c,
                                   data->getReference()->hnreHighestData().mbNucleusOffApprox,
                                   data->getReference()->highestHNRECheckpoints, settings.fractal.reference,
                                   settings.fractal.general, settings.explore.locator, app.getFnLocate(startTime))
                                .stmsLocate(data->getReference()->dcMax, &locateResult);
                if (result == RFFResult::TERMINATED)
                    return;

                if (result != RFFResult::SUCCESS) {
                    vkh::logger::log_err("Failed to locate minibrot!");
                    return;
                }

                FractalSettings frt = settings.fractal;
                frt.reference.center = locateResult.center;
                frt.general.logZoom = locateResult.logZoom;
                const dex dcMax = app.calcDcMax(frt.general.logZoom, settings.render.display.clarityMultiplier);
                const int64_t refExp10 = Perturbator::getExp10WithSettings(frt.reference, frt.general.logZoom);
                if (app.createAppropriateRenderData(settings.render.computeShader.use, frt.general.logZoom, startTime,
                                                    frt, dcMax, refExp10,
                                                    data->getReference()->calcTotalLength()) == RFFResult::SUCCESS) {

                    settings.fractal.reference.reuse = true;
                    app.getRequests().requestRecompute();
                }
            });
        }
        if (disable)
            ImGui::EndDisabled();
    }

    void FnExplore::locateMinibrot(RFF2 &app) {

        Settings &settings = app.getSettings();
        const MB2RenderDataBase *data = app.getCurrentRenderData();
        const bool disabled = !data || !data->getReference();
        if (disabled)
            ImGui::BeginDisabled();

        if (!settings.fractal.reference.reuse) {
            ImGui::Separator();

            ImGui::Checkbox("Burst-locate", &settings.explore.locator.burst);
            ImGuiUtils::HelpMarker("It significantly increases locate speed at the expense of stability.");

            if (ImGui::Button("Locate Minibrot", ImVec2(-FLT_MIN, 0))) {

                app.getState().cancel();
                app.getState().createThread([&app, data, &settings] {
                    const auto ref = data->getReference();

                    if (ref == nullptr) {
                        vkh::logger::log_err("Please wait until the calculation is complete.");
                        return;
                    }

                    if (data->getReference()->hnreCount() > 1) {
                        Utilities::updateNotice("\"Locate Minibrot\" feature in HNRE reference");
                        return;
                    }

                    const double startTime = app.rootWindowContext->getWindow()->getTime();

                    MB2LocateResult locateResult;
                    const RFFResult result =
                            MB2Locator(app.getState(), data->getReference()->c,
                                       data->getReference()->hnreHighestData().mbNucleusOffApprox,
                                       data->getReference()->highestHNRECheckpoints, settings.fractal.reference,
                                       settings.fractal.general, settings.explore.locator, app.getFnLocate(startTime))
                                    .stmsLocate(data->getReference()->dcMax, &locateResult);
                    if (result == RFFResult::TERMINATED)
                        return;

                    if (result != RFFResult::SUCCESS) {
                        vkh::logger::log_err("Failed to locate minibrot!");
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

} // namespace merutilm::rff2
