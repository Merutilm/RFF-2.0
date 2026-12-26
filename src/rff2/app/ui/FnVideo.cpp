//
// Created by Merutilm on 2025-06-08.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#include "FnVideo.hpp"

#include <future>

#include "../../constants/Constants.hpp"
#include "../../io/RFFLocationBinary.hpp"
#include "../../io/RFFStaticMapBinary.hpp"
#include "../../preset/shader/bloom/ShdBloomPresets.hpp"
#include "../../preset/shader/fog/ShdFogPresets.hpp"
#include "../../preset/shader/stripe/ShdStripePresets.hpp"
#include "../../preset/shader/surface/ShdSurfacePresets.hpp"
#include "../../util/Utilities.h"
#include "../IOUtilities.h"
#include "../VideoWindow.hpp"
#include "SettingsPanel.hpp"


namespace merutilm::rff2 {

    void FnVideo::dataSettings(RFF2 &app, SettingsPanel &panel) {

        if (!panel.beginCard("Keyframes"))
            return;
        auto &[defaultZoomIncrement, isStatic] = app.getSettings().video.data;

        if (panel.inputDouble("Zoom Increment", &defaultZoomIncrement)) {
            defaultZoomIncrement = std::clamp(defaultZoomIncrement, 1.25, 8.0);
        }

        panel.help("Set the log-Zoom interval between two adjacent video keyframes.");

        panel.checkbox("Static Data", &isStatic);
        panel.help("Generates using .png image instead of data file. all shaders will be disabled "
                   "when trying to generate video data.\n"
                   "The keyframes of the HNRE loop can be generated only if this is turned on.");
        generateVidKeyframes(app, panel);
        panel.endCard();
    }
    void FnVideo::animationSettings(RFF2 &app, SettingsPanel &panel) {

        if (!panel.beginCard("Animation"))
            return;
        auto &[overZoom, showText, mps, paletteSmoothing] = app.getSettings().video.animation;
        panel.inputFloat("Over Zoom", &overZoom);
        panel.help("Zoom the final video data.");

        panel.checkbox("Show Text", &showText);
        panel.help("Show the text on video.");

        panel.inputFloat("Zoom Speed", &mps);
        panel.help("Sets the zoom speed, Number of Map(.rfm) data used per second in video");

        if (panel.inputScalar("Palette Smoothing", ImGuiDataType_U32, &paletteSmoothing)) {
            paletteSmoothing = std::clamp(paletteSmoothing, 1u, Constants::Fractal::MAX_PALETTE_SMOOTHING);
        }
        panel.help("Number of Map(.rfm) data to change the color of the same point, used by the automatic interval.\n"
                   "The colors change slowly if this is large, but they are less evenly distributed.");
        panel.endCard();
    }
    void FnVideo::exportSettings(RFF2 &app, SettingsPanel &panel) {

        if (!panel.beginCard("Export"))
            return;
        auto &[fps, quality] = app.getSettings().video.exportation;
        panel.inputFloat("FPS", &fps);
        panel.help("Set the fps of the video to export.");
        if (panel.inputScalar("Quality", ImGuiDataType_U16, &quality)) {
            quality = std::clamp(quality, Constants::VideoConfig::MIN_QUALITY, Constants::VideoConfig::MAX_QUALITY);
        }
        panel.help("Sets the quality of the video to export, 1 to 51.\n"
                   "The quality is better and the file is larger if this is small.\n"
                   "It is used only if the video is encoded by the GPU (NVENC).");
        exportZoomingVideo(app, panel);
        panel.endCard();
    }
    void FnVideo::generateVidKeyframes(RFF2 &app, SettingsPanel &panel) {
        if (!app.getKeyframeProgressInfo().keyframeGenerating) {
            // the map file cannot contain the levels omitted by the loop, but the image does not require them
            const bool isStatic = app.getSettings().video.data.isStatic;
            ImGui::BeginDisabled(app.getSettings().fractal.hnre.lockLocationForHNRELoop && !isStatic);
            const bool clicked = panel.button("Generate Video Keyframes", ImVec2(-FLT_MIN, 0), true);
            ImGui::EndDisabled();
            if (clicked) {
                auto dirPtr = IOUtilities::ioDirectoryDialog();

                if (dirPtr == nullptr) {
                    return;
                }


                app.getBackgroundThreads().createThread([&app, isStatic,
                                                         dirPtr = std::move(dirPtr)](BackgroundThread &thread) {
                    auto &state = app.getState();
                    double &logZoom = app.getSettings().fractal.general.logZoom;

                    if (!app.getWindowContext().getWindow()->canRenderNow()) {
                        vkh::logger::log_err("Window is currently minimized or inactive");
                        return;
                    }

                    const auto &dir = *dirPtr;
                    bool nextFrame = false;
                    Settings &settings = app.getSettings();
                    const VideoSettings &videoSettings = settings.video;

                    if (isStatic) {
                        settings.shader.stripe = ShdStripePresets(ShdStripePresets::Type::DISABLED).genStripe();
                        settings.shader.surface = ShdSurfacePresets(ShdSurfacePresets::Type::DISABLED).genSurface();
                        settings.shader.edgeGlow = {};
                        settings.shader.fog = ShdFogPresets(ShdFogPresets::Type::DISABLED).genFog();
                        settings.shader.bloom = ShdBloomPresets(ShdBloomPresets::Type::DISABLED).genBloom();
                        settings.shader.lightRays = {};
                        settings.shader.toneMapping = {};
                        app.getRequests().requestShader();
                        thread.waitUntil([&app] { return !app.getRequests().shaderRequested; });
                    }
                    const double increment = std::log10(videoSettings.data.defaultZoomIncrement);

                    const auto exportLocation = [&dir](const FractalSettings &fractal) {
                        const auto &center = fractal.reference.center;
                        RFFBinary::exportFile(
                                RFFLocationBinary(fractal.general.logZoom, center.real.to_string(),
                                                  center.imag.to_string(), fractal.perturbation.logMaxIteration,
                                                  fractal.hnre.hnrePeriodRequests,
                                                  fractal.hnre.hnreInterferenceTolerancePower),
                                IOUtilities::generateFilename(dir, Constants::File::EXT_LOCATION, nullptr).string());
                    };
                    // Compressing the map is slow, so it is saved while the next one is calculated.
                    // Only one map is saved at once, so the file numbers are in order and the maps are not accumulated.
                    std::future<void> saving;
                    const auto waitSaving = [&saving] {
                        if (saving.valid())
                            saving.get();
                    };

                    // Any other recompute request cancels the generation, because the settings can be changed.
                    UpdateRequests &requests = app.getRequests();
                    uint64_t requestCount = requests.recomputeRequestCount;
                    const auto isInterrupted = [&requests, &requestCount] {
                        return requests.recomputeRequestCount != requestCount;
                    };

                    app.getKeyframeProgressInfo().keyframeGenerating = true;


                    while (logZoom > Constants::Fractal::ZOOM_MIN) {
                        // the button pressed after the previous keyframe was finished must not complete this one
                        app.getKeyframeProgressInfo().setCurrentframeAsCompleted = false;
                        if (nextFrame || requests.recomputeRequestedState == ComputeState::CANCELLED) {
                            // incomplete frame
                            requests.requestRecompute();
                            ++requestCount;
                        }
                        thread.waitUntil([&app, &requests, &isInterrupted] {
                            const ComputeState cs = requests.recomputeRequestedState;

                            return isInterrupted() || cs == ComputeState::IDLE || cs == ComputeState::CANCELLED ||
                                   app.getKeyframeProgressInfo().setCurrentframeAsCompleted;
                        });

                        {
                            std::scoped_lock lock(app.getKeyframeProgressInfo().mutex);
                            if (isInterrupted() || requests.recomputeRequestedState == ComputeState::CANCELLED) {
                                waitSaving();
                                vkh::logger::log("Keyframe generation cancelled.");
                                app.getKeyframeProgressInfo().keyframeGenerating = false;
                                return;
                            }

                            if (app.getKeyframeProgressInfo().setCurrentframeAsCompleted) {
                                state.cancel();
                                app.getKeyframeProgressInfo().setCurrentframeAsCompleted = false;
                            }
                        }


                        if (isStatic) {
                            app.getRequests().requestCreateImage(
                                    IOUtilities::generateFilename(dir, Constants::File::EXT_IMAGE, nullptr).string());
                            thread.waitUntil([&app] { return !app.getRequests().createImageRequested; });
                            RFFStaticMapBinary(logZoom, app.getIterationBufferWidth(), app.getIterationBufferHeight())
                                    .exportAsKeyframe(dir);
                            // the zoom of the loop is not available as the location
                            if (!settings.fractal.hnre.lockLocationForHNRELoop)
                                exportLocation(settings.fractal);
                        } else {
                            waitSaving();
                            const auto data = app.getCurrentRenderData();
                            // the next calculation cannot start until the pixels are copied
                            std::scoped_lock lock(requests.recomputeMutex);
                            if (isInterrupted() || !data) // there is no reference if it was cancelled too early
                                continue;
                            saving = std::async(std::launch::async, [&dir, &exportLocation, map = app.generateMap(*data),
                                                                     fractal = settings.fractal] {
                                map.exportAsKeyframe(dir);
                                exportLocation(fractal);
                            });
                        }
                        logZoom -= increment;
                        nextFrame = true;
                    }
                    waitSaving();
                    app.getKeyframeProgressInfo().keyframeGenerating = false;
                });
            }
        }


        if (app.getKeyframeProgressInfo().keyframeGenerating) {
            if (panel.button("Mark Current Keyframe As Completed", ImVec2(-FLT_MIN, 0))) {
                std::scoped_lock lock(app.getKeyframeProgressInfo().mutex);
                app.getKeyframeProgressInfo().setCurrentframeAsCompleted = true;
                app.getBackgroundThreads().notifyAll();
            }
        }
    }
    void FnVideo::exportZoomingVideo(RFF2 &app, SettingsPanel &panel) {
        if (panel.button("Export Zooming Video", ImVec2(-FLT_MIN, 0), true)) {
            auto openPtr = IOUtilities::ioDirectoryDialog();

            if (openPtr == nullptr) {
                return;
            }
            auto savePtr = IOUtilities::ioFileDialog(Constants::File::DESC_VIDEO, IOUtilities::SAVE_FILE,
                                                     Constants::File::EXT_VIDEO);
            if (savePtr == nullptr) {
                return;
            }

            app.getBackgroundThreads().createThread([&app, settingsClone = app.getSettings(),
                                                     openPtr = std::move(openPtr),
                                                     savePtr = std::move(savePtr)](const BackgroundThread &) {
                const auto &open = *openPtr;
                const auto &save = *savePtr;
                VideoWindow::createVideo(app, open, save, settingsClone);
            });
        }

        auto &[mutex, ratio, remainedTimeStr] = app.getVideoProgressInfo();
        if (ratio > 0) {
            std::scoped_lock lock(mutex);
            ImGui::ProgressBar(static_cast<float>(ratio));
            panel.text("%s", remainedTimeStr.data());
        }
    }

} // namespace merutilm::rff2
