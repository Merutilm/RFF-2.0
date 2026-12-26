//
// Created by Merutilm on 2025-05-14.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#include "FnRender.hpp"

#include "../../util/Utilities.h"
#include "../RFF2.hpp"
#include "FnPreset.hpp"
#include "SettingsPanel.hpp"
#include "imgui.h"

namespace merutilm::rff2 {

    void FnRender::setResolutionProperties(RFF2 &app, SettingsPanel &panel) {

        auto [width, height] = app.getWindowContext().getSwapchain().getSwapchainExtent();
        const float clarityMultiplier = app.getSettings().render.display.clarityMultiplier;
        static std::array resolutionTemp{width, height};
        static float clarityMultiplierTemp = clarityMultiplier;
        static bool valueChanged = false;
        if (!panel.beginCard("Resolution"))
            return;

        FnPreset::resolution(app, panel);
        if (panel.inputScalarN("Window Size", ImGuiDataType_U32, resolutionTemp.data(), 2)) {
            resolutionTemp[0] = std::max(resolutionTemp[0], Constants::Render::MIN_WINDOW_WIDTH);
            resolutionTemp[1] = std::max(resolutionTemp[1], Constants::Render::MIN_WINDOW_HEIGHT);
            valueChanged = true;
        }

        if (panel.dragFloat("Clarity Multiplier", &clarityMultiplierTemp, Constants::UI::CLARITY_MULTIPLIER_UNIT,
                            Constants::Render::MIN_CLARITY_MULTIPLIER, Constants::Render::MAX_CLARITY_MULTIPLIER)) {
            clarityMultiplierTemp = std::clamp(clarityMultiplierTemp, Constants::Render::MIN_CLARITY_MULTIPLIER,
                                               Constants::Render::MAX_CLARITY_MULTIPLIER);
            valueChanged = true;
        }

        if (panel.button("Load Current", ImVec2(-FLT_MIN, 0))) {
            resolutionTemp[0] = width;
            resolutionTemp[1] = height;
            clarityMultiplierTemp = clarityMultiplier;
            valueChanged = false;
        }


        const VkExtent2D swapchainExtent = {resolutionTemp[0], resolutionTemp[1]};
        const VkExtent2D calcExtent = RendererUtils::getInternalImageExtent(swapchainExtent, clarityMultiplierTemp);

        const std::string str = std::format("Apply {:d} x {:d}", calcExtent.width, calcExtent.height);

        if (!valueChanged)
            ImGui::BeginDisabled();

        if (panel.button(str.data(), ImVec2(-FLT_MIN, 0), true)) {
            app.getWindowContext().getWindow()->setResolution(static_cast<int>(resolutionTemp[0]),
                                                              static_cast<int>(resolutionTemp[1]));
            app.getSettings().render.display.clarityMultiplier = clarityMultiplierTemp;
            app.getRequests().requestResize(swapchainExtent);
            valueChanged = false;
        } else if (!valueChanged)
            ImGui::EndDisabled();
        panel.endCard();
    }

    void FnRender::setRenderProperties(RFF2 &app, SettingsPanel &panel) {

        if (!panel.beginCard("Performance"))
            return;
        float &fps = app.getSettings().render.display.fps;

        constexpr uint32_t minThreads = 1;
        const uint32_t maxThreads = std::thread::hardware_concurrency();
        constexpr uint32_t minSize = 4;
        constexpr uint32_t maxSize = 128;

        FnPreset::display(app, panel);
        if (panel.sliderFloat("Framerate", &fps, Constants::Render::MIN_FPS, Constants::Render::MAX_FPS)) {
            fps = std::clamp(fps, Constants::Render::MIN_FPS, Constants::Render::MAX_FPS);
            app.getWindowContext().getWindow()->initializerSettings.framerate = fps;
        }
        panel.help("Sets the Framerate.");

        panel.sliderScalar("Render Block Size", ImGuiDataType_U32, &app.getSettings().render.display.blockSize,
                           &minSize, &maxSize);
        panel.help("Sets the Block size of the render group");

        panel.sliderScalar("Threads", ImGuiDataType_U32, &app.getSettings().fractal.general.threads, &minThreads,
                           &maxThreads);
        panel.help("Sets the number of threads while rendering an image.");
        panel.endCard();
    }


    void FnRender::setComputeShader(RFF2 &app, SettingsPanel &panel) {

        if (!app.engine->getCore().getPhysicalDeviceLoader().getPhysicalDeviceFeatures().shaderInt64)
            return;

        if (!panel.beginCard("Compute Shader"))
            return;

        auto &[use, preferredBatchDuration, allowedGlitchPixelCount, completelyIgnoreMpa, automaticAcceptMpaBatches,
               interpolateIsolated] = app.getSettings().render.computeShader;

        if (app.engine->getCore().getPhysicalDeviceLoader().getPhysicalDeviceFeatures().shaderInt64) {
            FnPreset::computeShader(app, panel);
            panel.checkbox("Use GPU", &use);
            panel.help("Use Compute shader instead of multithreading. "
                       "it is only available for single-precision values down to 1e-35, "
                       "uncompressed MP table and uncompressed reference.");


            if (panel.inputFloat("Batch Duration", &preferredBatchDuration)) {
                preferredBatchDuration = std::clamp(preferredBatchDuration, 0.01f, 10.f);
            }
            panel.help("Sets the preferred batch duration of compute shader. "
                       "The batch size starts at 128 and is doubled when the dispatch time is "
                       "shorter than this duration.");

            if (panel.inputScalar("Allowed Glitch Pixels", ImGuiDataType_U32, &allowedGlitchPixelCount)) {
                allowedGlitchPixelCount = std::max(allowedGlitchPixelCount, 0u);
            }
            panel.help("If a few pixels are abnormally iterated, skip those pixels.");

            panel.checkbox("Ignore MP-Approx", &completelyIgnoreMpa);
            panel.help("Ignores MPA. finding appropriate pa from mp-table on gpu-level is so expensive.");

            if (completelyIgnoreMpa) {
                ImGui::BeginDisabled();
            }
            panel.inputScalar("Automatic Accept Batches", ImGuiDataType_U32, &automaticAcceptMpaBatches);
            panel.help("MP-Approximation is automatically used for the first few batches. After "
                       "that, it is no longer used. set 0 to fully use.");

            if (completelyIgnoreMpa) {
                ImGui::EndDisabled();
            }

            panel.checkbox("Interpolate Isolated", &interpolateIsolated);
        }
        panel.endCard();
    }


} // namespace merutilm::rff2
