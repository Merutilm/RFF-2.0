//
// Created by Merutilm on 2025-05-16.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#include "FnShader.hpp"
#include "FnPreset.hpp"
#include "ImGuiUtils.hpp"
#include "SettingsPanel.hpp"
#include "imgui.h"

#include "../../io/KFRColorLoader.hpp"
#include "../../preset/shader/bloom/ShdBloomPresets.hpp"
#include "../../preset/shader/color/ShdColorPresets.hpp"
#include "../../preset/shader/edge_glow/ShdEdgeGlowPresets.hpp"
#include "../../preset/shader/fog/ShdFogPresets.hpp"
#include "../../preset/shader/light_rays/ShdLightRaysPresets.hpp"
#include "../../preset/shader/palette/ShdPalettePresets.hpp"
#include "../../preset/shader/stripe/ShdStripePresets.hpp"
#include "../../preset/shader/surface/ShdSurfacePresets.hpp"
#include "../../preset/shader/tone_mapping/ShdToneMappingPresets.hpp"
#include "../../util/PaletteGenerator.hpp"

namespace merutilm::rff2 {
    namespace {
        constexpr float MAX_KEY_POSITION = 0.999f; // 1 is the same as 0

        bool isColorUsed(const ShdColorSettings &color) {
            const ShdColorSettings disabled = ShdColorPresets(ShdColorPresets::Type::DISABLED).genColor();
            return color.gamma != disabled.gamma || color.exposure != disabled.exposure || color.hue != disabled.hue ||
                   color.saturation != disabled.saturation || color.brightness != disabled.brightness ||
                   color.contrast != disabled.contrast;
        }
    }

    void FnShader::palette(RFF2 &app, SettingsPanel &panel) {

        if (!panel.beginCard("Palette", [&] {
                FnPreset::palette(app);
                return true;
            }))
            return;

        ShdPaletteSettings &palette = app.getSettings().shader.palette;
        auto &[colors, interiorColor, iterationColoring, singleIterationColoring, iterationInterval, offsetRatio,
               animationSpeed, autoInterval, intervalCycles, equalize, trimRatio, levels, loopLevels, visibleBegin,
               visibleEnd, hiddenBegin, hiddenEnd] = palette;

        // the callbacks of this frame must be paired even if the checkbox is changed
        const bool intervalDisabled = autoInterval.use;
        if (intervalDisabled)
            ImGui::BeginDisabled();
        if (panel.dragFloat("Iteration Interval", &iterationInterval, Constants::UI::UNLIMITED_DRAG_SPEED,
                            Constants::UI::UNLIMITED_MIN_DRAG_SCALAR, Constants::UI::UNLIMITED_MAX_DRAG,
                            Constants::UI::UNLIMITED_FMT_DRAG, ImGuiSliderFlags_Logarithmic)) {
            iterationInterval = std::max(iterationInterval, FLT_MIN);
            app.getRequests().requestShader();
        }
        if (intervalDisabled)
            ImGui::EndDisabled();
        panel.help("Required iterations for the palette to cycle once.\n"
                   "It is the period of the level 1 if the palette has multiple levels.");

        autoIntervalUsage(app, panel, autoInterval, "Auto Iteration Interval",
                          "Uses the difference between the minimum and the maximum iteration of the image as the "
                          "Iteration Interval.\n"
                          "The palette starts from the minimum iteration, and it is updated while rendering.");

        if (autoInterval.use) {
            if (panel.checkbox("Equalize Colors", &equalize)) {
                app.getRequests().requestShader();
            }
            panel.help("The color is determined by the rank of the iteration in the image, so all colors "
                       "have a similar area.\n"
                       "The gap of the colors is not proportional to the iteration.");
            autoIntervalCycles(app, panel, "Interval Cycles", intervalCycles);

            if (equalize) {
                autoIntervalLimits(app, panel, autoInterval,
                                   "Sets the log scale of the minimum iterations for the palette to cycle once.\n"
                                   "Only a part of the palette is used if the difference of the iterations is too "
                                   "small.",
                                   "Sets the log scale of the maximum iterations for the palette to cycle once.\n"
                                   "Decrease this if the color hardly changes where only a few pixels exist. "
                                   "The palette can be repeated more than the Interval Cycles.\n"
                                   "The color is proportional to the iteration if it is same as the minimum.");
            } else {
                float trimPercent = trimRatio * 100;
                if (panel.sliderFloat("Trim Ratio", &trimPercent, 0, Constants::Fractal::MAX_PALETTE_TRIM_RATIO * 100,
                                      "%.1f%%", ImGuiSliderFlags_AlwaysClamp)) {
                    trimRatio = trimPercent / 100;
                    app.getRequests().requestShader();
                }
                panel.help("The lowest and the highest pixels are ignored by the interval.\n"
                           "Increase this if a few pixels make the image almost monochrome.");
                autoIntervalLimits(app, panel, autoInterval);
                autoIntervalCurrent(app, panel, "Current Interval", ModularChannel::PALETTE);
            }
        }

        static size_t selectedLevel = 0;
        selectedLevel = std::min(selectedLevel, levels.size() - 1);
        paletteLevels(app, panel, selectedLevel);
        paletteLevel(app, panel, selectedLevel);

        std::array interiorRaw = {interiorColor.r, interiorColor.g, interiorColor.b};
        if (panel.colorEdit3("Interior Color", interiorRaw.data(), ImGuiColorEditFlags_NoInputs)) {
            interiorColor = {interiorRaw[0], interiorRaw[1], interiorRaw[2], 1};
            app.getRequests().requestShader();
        }

        if (panel.button("Load KFR Palette", ImVec2(-FLT_MIN, 0))) {
            const auto loaded = KFRColorLoader::loadPaletteSettings();
            if (loaded.empty()) {
                vkh::logger::log_err("No colors found");
            } else {
                levels[selectedLevel].source = ShdPaletteColorSource::COLOR_LIST;
                palette.setLevelColors(selectedLevel, loaded);
                app.getRequests().requestShader();
            }
        }


        if (panel.sliderFloat("Offset Ratio", &offsetRatio, 0.0f, 1.0f)) {
            offsetRatio = std::clamp(offsetRatio, 0.0f, 1.0f);
            app.getRequests().requestShader();
        }
        panel.help("Start offset ratio of cycling palette. It is the ratio of the longest period.");


        if (panel.dragFloat("Animation Speed", &animationSpeed, Constants::UI::UNLIMITED_DRAG_SPEED,
                            Constants::UI::UNLIMITED_MIN_DRAG_ANIM, Constants::UI::UNLIMITED_MAX_DRAG,
                            Constants::UI::UNLIMITED_FMT_DRAG, ImGuiSliderFlags_Logarithmic)) {
            app.getRequests().requestShader();
        }
        panel.help("Color Animation Speed, The colors' offset(iterations) per second.");


        if (panel.dropdown("Iteration Coloring", &iterationColoring)) {
            app.getRequests().requestShader();
        }

        if (panel.dropdown("Single Iteration Coloring", &singleIterationColoring)) {
            app.getRequests().requestShader();
        }
        panel.endCard();
    }
    void FnShader::stripe(RFF2 &app, SettingsPanel &panel) {

        if (!panel.beginCard("Stripe", panel.effectHeader<ShdStripePresets>(
                                               app, app.getSettings().shader.stripe,
                                               app.getSettings().shader.stripe.stripeType != ShdStripeType::NONE,
                                               [](auto &s) { s.stripeType = ShdStripeType::NONE; })))
            return;
        auto &[stripeType, firstInterval, secondInterval, opacity, offset, animationSpeed, iterationColoring,
               autoInterval, firstIntervalCycles, secondIntervalCycles, lineWidth] = app.getSettings().shader.stripe;

        if (panel.dropdown("Stripe Type", &stripeType)) {
            app.getRequests().requestShader();
        }

        if (stripeType == ShdStripeType::CONTOUR) {
            if (panel.sliderFloat("Line Width", &lineWidth, 0.5f, 10)) {
                app.getRequests().requestShader();
            }
            panel.help("Sets the width of the lines in pixels, if the width of the image is 1280.\n"
                       "The width is constant regardless of the slope. The line of the Interval 2 is twice "
                       "as thick.");
        }

        // the callbacks of this frame must be paired even if the checkbox is changed
        const bool intervalDisabled = autoInterval.use;
        if (intervalDisabled)
            ImGui::BeginDisabled();
        if (panel.dragFloat("Interval 1", &firstInterval, Constants::UI::UNLIMITED_DRAG_SPEED,
                            Constants::UI::UNLIMITED_MIN_DRAG_SCALAR, Constants::UI::UNLIMITED_MAX_DRAG,
                            Constants::UI::UNLIMITED_FMT_DRAG, ImGuiSliderFlags_Logarithmic)) {
            firstInterval = std::max(firstInterval, FLT_MIN);
            app.getRequests().requestShader();
        }
        panel.help("Sets the first Stripe Interval");


        if (panel.dragFloat("Interval 2", &secondInterval, Constants::UI::UNLIMITED_DRAG_SPEED,
                            Constants::UI::UNLIMITED_MIN_DRAG_SCALAR, Constants::UI::UNLIMITED_MAX_DRAG,
                            Constants::UI::UNLIMITED_FMT_DRAG, ImGuiSliderFlags_Logarithmic)) {
            secondInterval = std::max(secondInterval, FLT_MIN);
            app.getRequests().requestShader();
        }
        panel.help("Sets the second Stripe Interval");
        if (intervalDisabled)
            ImGui::EndDisabled();

        autoIntervalUsage(app, panel, autoInterval, "Auto Stripe Interval",
                          "Uses the difference between the minimum and the maximum iteration of the image as the "
                          "Interval 1 and 2.\n"
                          "The stripe starts from the minimum iteration, and it is updated while rendering.");

        if (autoInterval.use) {
            autoIntervalCycles(app, panel, "Interval 1 Cycles", firstIntervalCycles);
            autoIntervalCycles(app, panel, "Interval 2 Cycles", secondIntervalCycles);
            autoIntervalLimits(app, panel, autoInterval);
            autoIntervalCurrent(app, panel, "Current Interval 1", ModularChannel::STRIPE1);
            autoIntervalCurrent(app, panel, "Current Interval 2", ModularChannel::STRIPE2);
        }

        if (panel.sliderFloat("Opacity", &opacity, 0.0f, 1.0f)) {
            app.getRequests().requestShader();
        }
        panel.help("Sets the opacity of stripes.");


        if (panel.dragFloat("Offset", &offset, Constants::UI::UNLIMITED_DRAG_SPEED,
                            Constants::UI::UNLIMITED_MIN_DRAG_SCALAR, Constants::UI::UNLIMITED_MAX_DRAG,
                            Constants::UI::UNLIMITED_FMT_DRAG, ImGuiSliderFlags_Logarithmic)) {
            app.getRequests().requestShader();
        }
        panel.help("Start offset iteration of stripes.");

        if (panel.dragFloat("Animation Speed", &animationSpeed, Constants::UI::UNLIMITED_DRAG_SPEED,
                            Constants::UI::UNLIMITED_MIN_DRAG_ANIM, Constants::UI::UNLIMITED_MAX_DRAG,
                            Constants::UI::UNLIMITED_FMT_DRAG, ImGuiSliderFlags_Logarithmic)) {
            app.getRequests().requestShader();
        }
        panel.help("Sets the stripe animation speed.");
        if (panel.dropdown("Iteration Coloring", &iterationColoring)) {
            app.getRequests().requestShader();
        }
        panel.endCard();
    }
    void FnShader::surface(RFF2 &app, SettingsPanel &panel) {

        if (!panel.beginCard("Surface", panel.effectHeader<ShdSurfacePresets>(
                                                app, app.getSettings().shader.surface,
                                                app.getSettings().shader.surface.depth != 0, [](auto &s) {
                                                    s.depth = 0;
                                                    s.distortionStrength = 0;
                                                    s.waveStrength = 0;
                                                })))
            return;
        auto &[depth, shadowBrightness, shadowOpacity, lightZenith, lightAzimuth, lightSharpness, lightStrength,
               distortionStrength, reflectionRatio, refractionRatio, waveFrequency, waveOffset, waveSpeed,
               waveStrength, autoInterval, iridescenceStrength, iridescenceThickness, iridescenceVariation,
               metallicStrength, metallicRoughness] = app.getSettings().shader.surface;


        if (panel.dragFloat("Depth", &depth, Constants::UI::DRAG_SPEED_SLOPE, Constants::UI::MIN_DRAG_SLOPE,
                            Constants::UI::MAX_DRAG_SLOPE, Constants::UI::FMT_SLOPE, ImGuiSliderFlags_Logarithmic)) {
            app.getRequests().requestShader();
        }

        autoIntervalUsage(app, panel, autoInterval, "Auto Depth Scale",
                          "Divides the slope by the difference between the minimum and the maximum iteration of the "
                          "image.\n"
                          "The height of the whole image is always the same as Depth, regardless of the zoom.");

        if (autoInterval.use) {
            autoIntervalLimits(app, panel, autoInterval);
            autoIntervalCurrent(app, panel, "Current Divisor", ModularChannel::SLOPE);
        }
        if (panel.sliderFloat("Shadow Brightness", &shadowBrightness, 0, 1)) {
            app.getRequests().requestShader();
        }
        if (panel.sliderFloat("Shadow Opacity", &shadowOpacity, 0, 1)) {
            app.getRequests().requestShader();
        }
        if (!panel.isSearching())
            ImGui::Spacing();

        if (panel.sliderFloat("Light Zenith", &lightZenith, 0, 360)) {
            app.getRequests().requestShader();
        }
        if (panel.sliderFloat("Light Azimuth", &lightAzimuth, 0, 360)) {
            app.getRequests().requestShader();
        }
        if (panel.sliderFloat("Light Sharpness", &lightSharpness, 1, 256)) {
            app.getRequests().requestShader();
        }
        if (panel.sliderFloat("Light Strength", &lightStrength, 0, 2)) {
            app.getRequests().requestShader();
        }

        if (!panel.isSearching())
            ImGui::Spacing();

        if (panel.sliderFloat("Distortion Strength", &distortionStrength, 0, 1)) {
            app.getRequests().requestShader();
        }
        if (panel.sliderFloat("Reflection Ratio", &reflectionRatio, 0, 1)) {
            app.getRequests().requestShader();
        }
        if (panel.sliderFloat("Refraction Ratio", &refractionRatio, 1, 3)) {
            app.getRequests().requestShader();
        }
        if (!panel.isSearching())
            ImGui::Spacing();

        if (panel.sliderFloat("Wave Frequency", &waveFrequency, 0.1f, 2)) {
            app.getRequests().requestShader();
        }
        std::array wo = {waveOffset.x, waveOffset.y};
        if (panel.sliderFloat2("Wave Offset", wo.data(), 0, 1)) {
            waveOffset = {wo[0], wo[1]};
            app.getRequests().requestShader();
        }
        if (panel.sliderFloat("Wave Speed", &waveSpeed, 0, 4)) {
            app.getRequests().requestShader();
        }
        if (panel.sliderFloat("Wave Strength", &waveStrength, 0, 4)) {
            app.getRequests().requestShader();
        }
        if (!panel.isSearching())
            ImGui::Spacing();

        // the texture is not visible on the flat surface
        ImGui::BeginDisabled(depth == 0);
        if (panel.sliderFloat("Iridescence Strength", &iridescenceStrength, 0, 2)) {
            app.getRequests().requestShader();
        }
        panel.help("Colors the slope like the soap bubble. The brightness is not changed.");
        if (panel.sliderFloat("Iridescence Thickness", &iridescenceThickness, 50, 2000, "%.0f nm")) {
            app.getRequests().requestShader();
        }
        panel.help("Sets the thickness of the film. The colors are repeated more if it is thicker.");
        if (panel.sliderFloat("Iridescence Variation", &iridescenceVariation, 0, 1)) {
            app.getRequests().requestShader();
        }
        panel.help("Sets how much the thickness depends on the direction of the slope.");
        if (!panel.isSearching())
            ImGui::Spacing();

        if (panel.sliderFloat("Metallic Strength", &metallicStrength, 0, 1)) {
            app.getRequests().requestShader();
        }
        panel.help("Reflects the virtual studio which has the bright ceiling and two lights. It is rotated "
                   "by the Light Azimuth.");
        if (panel.sliderFloat("Metallic Roughness", &metallicRoughness, 0, 1)) {
            app.getRequests().requestShader();
        }
        panel.help("The reflection is blurred if it is greater.");
        ImGui::EndDisabled();
        panel.endCard();
    }

    void FnShader::edgeGlow(RFF2 &app, SettingsPanel &panel) {

        if (!panel.beginCard("Edge Glow",
                             panel.effectHeader<ShdEdgeGlowPresets>(app, app.getSettings().shader.edgeGlow,
                                                                    app.getSettings().shader.edgeGlow.isUsed(),
                                                                    [](auto &s) { s.strength = 0; })))
            return;
        auto &[strength, depth, sharpness, color, autoInterval] = app.getSettings().shader.edgeGlow;

        if (panel.sliderFloat("Strength", &strength, 0, 2)) {
            app.getRequests().requestShader();
        }
        panel.help("Sets the brightness of the steep slope. Set 0 to disable it.");
        if (panel.dragFloat("Depth", &depth, Constants::UI::DRAG_SPEED_SLOPE, Constants::UI::MIN_DRAG_SLOPE,
                            Constants::UI::MAX_DRAG_SLOPE, Constants::UI::FMT_SLOPE, ImGuiSliderFlags_Logarithmic)) {
            app.getRequests().requestShader();
        }
        panel.help("Same as Depth of the surface, but it is used only by the edge glow.");

        autoIntervalUsage(app, panel, autoInterval, "Auto Depth Scale",
                          "Divides the slope by the difference between the minimum and the maximum iteration of the "
                          "image.");
        if (autoInterval.use)
            autoIntervalLimits(app, panel, autoInterval);

        if (panel.sliderFloat("Sharpness", &sharpness, 0.5f, 16)) {
            app.getRequests().requestShader();
        }
        panel.help("Only the steeper slope is brightened if it is greater.");
        if (panel.colorEdit3("Color", &color.x)) {
            app.getRequests().requestShader();
        }
        panel.endCard();
    }
    void FnShader::color(RFF2 &app, SettingsPanel &panel) {

        if (!panel.beginCard("Color",
                             panel.effectHeader<ShdColorPresets>(
                                     app, app.getSettings().shader.color, isColorUsed(app.getSettings().shader.color),
                                     [](auto &s) { s = ShdColorPresets(ShdColorPresets::Type::DISABLED).genColor(); })))
            return;
        auto &[gamma, exposure, hue, saturation, brightness, contrast] = app.getSettings().shader.color;

        if (panel.sliderFloat("Gamma", &gamma, 0.5f, 1.5f)) {
            app.getRequests().requestShader();
        }
        panel.help("Sets the gamma.");
        if (panel.sliderFloat("Exposure", &exposure, -1, 1)) {
            app.getRequests().requestShader();
        }
        panel.help("Sets the exposure.");
        if (panel.sliderFloat("Hue", &hue, 0, 1)) {
            app.getRequests().requestShader();
        }
        panel.help("Sets the hue.");
        if (panel.sliderFloat("Saturation", &saturation, -1, 1)) {
            app.getRequests().requestShader();
        }
        panel.help("Sets the saturation.");
        if (panel.sliderFloat("Brightness", &brightness, -1, 1)) {
            app.getRequests().requestShader();
        }
        panel.help("Sets the brightness.");
        if (panel.sliderFloat("Contrast", &contrast, -1, 1)) {
            app.getRequests().requestShader();
        }
        panel.help("Sets the contrast.");
        panel.endCard();
    }
    void FnShader::fog(RFF2 &app, SettingsPanel &panel) {

        if (!panel.beginCard("Fog", panel.effectHeader<ShdFogPresets>(app, app.getSettings().shader.fog,
                                                                      app.getSettings().shader.fog.opacity > 0,
                                                                      [](auto &s) { s.opacity = 0; })))
            return;
        auto &[radius, opacity] = app.getSettings().shader.fog;

        if (panel.sliderFloat("Radius", &radius, 0, 1)) {
            radius = std::clamp(radius, 0.0f, 1.0f);
            app.getRequests().requestShader();
        }
        panel.help("Sets the radius of the fog.");
        if (panel.sliderFloat("Opacity", &opacity, 0, 1)) {
            app.getRequests().requestShader();
        }
        panel.help("Sets the opacity of the fog.");
        panel.endCard();
    }

    void FnShader::bloom(RFF2 &app, SettingsPanel &panel) {

        if (!panel.beginCard("Bloom", panel.effectHeader<ShdBloomPresets>(app, app.getSettings().shader.bloom,
                                                                          app.getSettings().shader.bloom.intensity > 0,
                                                                          [](auto &s) { s.intensity = 0; })))
            return;
        auto &[threshold, radius, softness, intensity, saturation] = app.getSettings().shader.bloom;

        if (panel.sliderFloat("Threshold", &threshold, 0, 1)) {
            threshold = std::clamp(threshold, 0.0f, 1.0f);
            app.getRequests().requestShader();
        }
        panel.help("Sets the threshold of the bloom.");
        if (panel.sliderFloat("Radius", &radius, 0, 1)) {
            radius = std::clamp(radius, 0.0f, 1.0f);
            app.getRequests().requestShader();
        }
        panel.help("Sets the radius of the bloom.");
        if (panel.sliderFloat("Softness", &softness, 0, 1)) {
            app.getRequests().requestShader();
        }
        panel.help("Sets the softness of the bloom.");
        if (panel.sliderFloat("Intensity", &intensity, 0, 1)) {
            app.getRequests().requestShader();
        }
        panel.help("Sets the intensity of the bloom.");
        if (panel.sliderFloat("Saturation", &saturation, -1, 1)) {
            app.getRequests().requestShader();
        }
        panel.help("Sets the saturation of the blurred light.");
        panel.endCard();
    }

    void FnShader::lightRays(RFF2 &app, SettingsPanel &panel) {

        if (!panel.beginCard("Light Rays",
                             panel.effectHeader<ShdLightRaysPresets>(app, app.getSettings().shader.lightRays,
                                                                     app.getSettings().shader.lightRays.intensity > 0,
                                                                     [](auto &s) { s.intensity = 0; })))
            return;
        auto &[intensity, length, decay, center] = app.getSettings().shader.lightRays;

        if (panel.sliderFloat("Intensity", &intensity, 0, 4)) {
            app.getRequests().requestShader();
        }
        panel.help("Spreads the bright colors from the center. Set 0 to disable it.\n"
                   "The Threshold of the bloom determines the bright colors.");
        if (panel.sliderFloat("Length", &length, 0, 1)) {
            app.getRequests().requestShader();
        }
        panel.help("Sets the length of the rays.");
        if (panel.sliderFloat("Decay", &decay, 0.8f, 1)) {
            app.getRequests().requestShader();
        }
        panel.help("The rays become darker faster if it is smaller.");
        if (panel.sliderFloat2("Center", &center.x, 0, 1)) {
            app.getRequests().requestShader();
        }
        panel.help("Sets the position of the light.");
        panel.endCard();
    }

    void FnShader::toneMapping(RFF2 &app, SettingsPanel &panel) {

        if (!panel.beginCard("Tone Mapping",
                             panel.effectHeader<ShdToneMappingPresets>(app, app.getSettings().shader.toneMapping,
                                                                       app.getSettings().shader.toneMapping.knee < 1,
                                                                       [](auto &s) { s.knee = 1; })))
            return;
        auto &[knee] = app.getSettings().shader.toneMapping;

        if (panel.sliderFloat("Knee", &knee, 0, 1)) {
            app.getRequests().requestShader();
        }
        panel.help("The colors brighter than this are compressed, to restore the details lost by the bloom "
                   "and the light rays. Set 1 to disable it.");
        panel.endCard();
    }
    void FnShader::noiseReduction(RFF2 &app, SettingsPanel &panel) {

        bool &enabled = app.getSettings().shader.noiseReduction.use;
        const auto header = [&] {
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x -
                                 ImGui::GetFrameHeight() * Constants::UI::SWITCH_WIDTH_RATIO);
            if (panel.toggleSwitch("##use", enabled)) {
                enabled = !enabled;
                app.getRequests().requestShader();
            }
            return enabled;
        };
        if (!panel.beginCard("Noise Reduction", header))
            return;
        auto &[unused, similarCountThreshold, differenceThreshold] = app.getSettings().shader.noiseReduction;

        constexpr uint32_t min = 0;
        constexpr uint32_t max = 8;
        if (panel.sliderScalar("Similar Pixel Count", ImGuiDataType_U32, &similarCountThreshold, &min, &max)) {
            similarCountThreshold = std::clamp(similarCountThreshold, min, max);
            app.getRequests().requestShader();
        }
        if (panel.sliderFloat("Difference Threshold", &differenceThreshold, 0, 1)) {
            app.getRequests().requestShader();
        }
        panel.endCard();
    }
#ifdef USE_EXPERIMENTAL_3D
    void FnShader::fractal3D(RFF2 &app, SettingsPanel &panel) {


        if (!panel.beginCard("3D"))
            return;
        auto &[use, altitude, rotation, distance, baseIteration, divisor] = app.getSettings().shader.fractal3D;

        panel.checkbox("Use", &use);

        if (panel.sliderFloat("Altitude", &altitude, 5, 89.99f)) {
            app.getRequests().requestShader();
        }

        if (panel.sliderFloat("Rotation", &rotation, 0, 360)) {
            app.getRequests().requestShader();
        }

        if (panel.sliderFloat("Distance", &distance, 0.2f, 2.0f)) {
            app.getRequests().requestShader();
        }


        if (panel.dragFloat("Base Iteration", &baseIteration, Constants::UI::UNLIMITED_DRAG_SPEED,
                            Constants::UI::UNLIMITED_MIN_DRAG_SCALAR, Constants::UI::UNLIMITED_MAX_DRAG,
                            Constants::UI::UNLIMITED_FMT_DRAG, ImGuiSliderFlags_Logarithmic)) {
            app.getRequests().requestShader();
        }


        if (panel.dragFloat("Depth Divisor", &divisor, Constants::UI::UNLIMITED_DRAG_SPEED,
                            Constants::UI::UNLIMITED_MIN_DRAG_SCALAR, Constants::UI::UNLIMITED_MAX_DRAG,
                            Constants::UI::UNLIMITED_FMT_DRAG, ImGuiSliderFlags_Logarithmic)) {
            divisor = std::max(divisor, FLT_MIN);
            app.getRequests().requestShader();
        }
        panel.endCard();
    }
#endif

    void FnShader::paletteLevels(RFF2 &app, SettingsPanel &panel, size_t &selected) {
        if (panel.isSearching())
            return; // they depend on the selected level, so they are not available outside of the page
        ShdPaletteSettings &palette = app.getSettings().shader.palette;
        auto &levels = palette.levels;
        const std::vector<ShdPaletteLayer> layers = palette.createLayers();
        const std::vector<float> &strengths = app.getPaletteStrengths();
        const bool fadedByPixel = palette.isFadedByPixel();
        const size_t remainedColors = Constants::Fractal::MAX_PALETTE_LEN - std::min(palette.colors.size(),
                                                                                     Constants::Fractal::MAX_PALETTE_LEN);
        const bool insertable = levels.size() < Constants::Fractal::MAX_PALETTE_LEVELS &&
                                palette.countLayers() < Constants::Fractal::MAX_PALETTE_LAYERS;

        if (!panel.beginCard("Levels"))
            return;
        std::optional<size_t> moved; // the lower one of two levels to be swapped
        if (ImGui::BeginTable("##LevelButtons", 5, ImGuiTableFlags_SizingStretchSame)) {
            const auto button = [](const char *label, const bool enabled) {
                ImGui::TableNextColumn();
                ImGui::BeginDisabled(!enabled);
                const bool clicked = ImGui::Button(label, ImVec2(-FLT_MIN, 0));
                ImGui::EndDisabled();
                return clicked;
            };
            if (button("Add", insertable && remainedColors >= Constants::Fractal::GRADIENT_COLORS)) {
                constexpr uint32_t DEFAULT_MULTIPLIER = 10;
                static int seed = 0;
                const ShdPaletteLevel level = {.periodMultiplier = DEFAULT_MULTIPLIER,
                                               .opacity = Constants::Fractal::DEFAULT_PALETTE_OPACITY,
                                               .source = ShdPaletteColorSource::GRADIENT,
                                               .gradient = {.keys = PaletteGenerator::createRandomKeys({.seed = seed++})}};
                palette.insertLevel(levels.size(), level, PaletteGenerator::createColors(level));
                selected = levels.size() - 1;
                app.getRequests().requestShader();
            }
            if (button("Duplicate", insertable && remainedColors >= palette.getLevelColorCount(selected))) {
                ShdPaletteLevel level = levels[selected];
                level.powerCount = 0;
                palette.insertLevel(selected + 1, level, palette.getLevelColors(selected));
                ++selected;
                app.getRequests().requestShader();
            }
            if (button("Remove", levels.size() > 1)) {
                palette.removeLevel(selected);
                selected = std::min(selected, levels.size() - 1);
                app.getRequests().requestShader();
            }
            if (button("Up", selected + 1 < levels.size()))
                moved = selected++;
            if (button("Down", selected > 0))
                moved = --selected;
            ImGui::EndTable();
        }
        if (moved) {
            ShdPaletteLevel level = levels[*moved];
            const auto span = palette.getLevelColors(*moved);
            const std::vector colors(span.begin(), span.end());
            // the periods are not moved
            std::swap(level.periodMultiplier, levels[*moved + 1].periodMultiplier);
            palette.removeLevel(*moved);
            palette.insertLevel(*moved + 1, std::move(level), colors);
            app.getRequests().requestShader();
        }

        for (size_t i = levels.size(); i-- > 0;) {
            ShdPaletteLevel &level = levels[i];
            ImGui::PushID(static_cast<int>(i));
            const auto colors = palette.getLevelColors(i);
            ImGuiUtils::ColorBar("##bar", {Constants::UI::PALETTE_BAR_WIDTH, ImGui::GetFrameHeight()},
                                 [&](const float position) { return PaletteGenerator::getColor(colors, position); });
            if (ImGui::IsItemClicked())
                selected = i;
            if (selected == i)
                ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(),
                                                    Constants::UI::SELECTED_COLOR_HIGHLIGHT, 0, 0,
                                                    Constants::UI::SELECTED_COLOR_THICKNESS);
            ImGui::SameLine();
            float strength = 0;
            for (size_t k = 0; k < std::min(layers.size(), strengths.size()); ++k) {
                if (layers[k].level == i)
                    strength = std::max(strength, strengths[k]);
            }
            if (i == 0 && !palette.isLooped())
                panel.text("1");
            else if (fadedByPixel)
                panel.text("%zu  x%u  %.2f", i + 1, level.periodMultiplier, level.opacity);
            else
                panel.text("%zu  x%u  %.2f / %.2f", i + 1, level.periodMultiplier, strength, level.opacity);
            if (level.powerCount > 0) {
                ImGui::SameLine();
                panel.text("(x%u^1..%u)", level.powerBase, level.powerCount);
            }
            ImGui::PopID();
        }
        // the layers can be changed by the buttons above
        const std::vector<ShdPaletteLayer> newLayers = palette.createLayers();
        if (palette.isLooped())
            panel.text("Loop : every x %.4g", newLayers.back().period * levels.front().periodMultiplier);
        else
            panel.text("Longest Period : level 1 x %.4g", newLayers.back().period);
        if (const size_t ignored = palette.countLayers() - newLayers.size(); ignored > 0) {
            ImGui::SameLine();
            panel.text("(%zu periods are ignored)", ignored);
        }
        panel.help("Up to 32 periods including the powers are available.\n"
                   "The level becomes transparent if its period is too long, because it is almost a single "
                   "color. The lower level is hidden if the period of the higher level is repeated enough "
                   "times.\n"
                   "This is determined for each pixel by the difference of the adjacent iterations.\n"
                   "If Equalize is used, the whole image has the same opacity, and the numbers of the level "
                   "are the current opacity and its maximum.");
        ImGui::BeginDisabled(palette.autoInterval.use ||
                             palette.iterationColoring != ShdIterationColoringMethod::LINEAR);
        if (panel.checkbox("Loop Levels", &palette.loopLevels))
            app.getRequests().requestShader();
        ImGui::EndDisabled();
        panel.help("Level 1 is used again after the highest level, with the longer period. This is repeated "
                   "infinitely, so no more levels are required for the larger iterations.\n"
                   "The Period Multiplier of level 1 is applied to the longest period of the highest level.\n"
                   "Available only if the coloring is linear and the interval is manual.");

        const auto repetitionRange = [&](const char *label, float &begin, float &end) {
            using namespace Constants::Fractal;

            ImGui::BeginDisabled(!fadedByPixel);
            if (panel.dragFloatRange2(label, &begin, &end, Constants::UI::PALETTE_REPETITION_DRAG_SPEED,
                                      MIN_PALETTE_REPETITION, MAX_PALETTE_REPETITION, "%.3g", nullptr,
                                      ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp)) {
                begin = std::min(begin, MAX_PALETTE_REPETITION / MIN_PALETTE_REPETITION_RATIO);
                end = std::max(end, begin * MIN_PALETTE_REPETITION_RATIO);
                app.getRequests().requestShader();
            }
            ImGui::EndDisabled();
        };

        repetitionRange("Visible Repetitions", palette.visibleBegin, palette.visibleEnd);
        panel.help("How many times the period is repeated in the height of the image.\n"
                   "The higher level appears from the first one, and it has its opacity from the second one.\n"
                   "Not available if the whole image has the same opacity.");

        repetitionRange("Hide Lower Repetitions", palette.hiddenBegin, palette.hiddenEnd);
        panel.help("How many times the period is repeated in the height of the image.\n"
                   "The lower levels are hidden from the first one, and they are completely hidden from the "
                   "second one.\n"
                   "If it is larger, the noise of the lower levels can be displayed longer.");

        if (palette.visibleBegin >= palette.hiddenEnd)
            panel.text("The opacity has no effect, because the lower levels are already hidden.");

        panel.endCard();
    }

    void FnShader::paletteLevel(RFF2 &app, SettingsPanel &panel, const size_t index) {
        if (panel.isSearching())
            return; // they depend on the selected level, so they are not available outside of the page
        ShdPaletteSettings &palette = app.getSettings().shader.palette;
        ShdPaletteLevel &level = palette.levels[index];
        const size_t layerCount = palette.countLayers();
        // the powers of this level can be replaced
        const size_t maxPowerCount = Constants::Fractal::MAX_PALETTE_LAYERS -
                                     std::min(layerCount - level.getPowerCount(), Constants::Fractal::MAX_PALETTE_LAYERS);
        bool changed = false;

        if (!panel.beginCard("Selected Level"))
            return;
        panel.text("Level %zu", index + 1);
        if (index > 0 || palette.loopLevels) {
            int multiplier = static_cast<int>(level.periodMultiplier);
            if (panel.inputInt("Period Multiplier", &multiplier)) {
                level.periodMultiplier = static_cast<uint32_t>(
                        std::clamp(multiplier, 1, static_cast<int>(Constants::Fractal::MAX_PALETTE_PERIOD_RANGE)));
                changed = true;
            }
            panel.help("How many times the period is longer than the lower level.\n"
                       "The lower level of level 1 is the highest level, if the levels are looped.");
        }
        changed |= palettePowers(panel, level, static_cast<uint32_t>(maxPowerCount));

        if (index > 0 || level.powerCount > 0 || palette.isLooped()) {
            changed |= panel.sliderFloat("Opacity", &level.opacity, 0, 1, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        }
        changed |=
                panel.sliderFloat("Level Offset Ratio", &level.offsetRatio, 0, 1, "%.3f", ImGuiSliderFlags_AlwaysClamp);
        changed |= panel.dragFloat("Animation Ratio", &level.animationRatio, 0.01f, -10, 10, "%.2f");
        panel.help("How much the level follows the Animation Speed.\n"
                   "It is not animated if it is 0, and reversed if it is negative.");

        if (panel.dropdown("Color Source", &level.source)) {
            if (level.source == ShdPaletteColorSource::GRADIENT && level.gradient.keys.empty())
                level.gradient = PaletteGenerator::toGradient(palette.getLevelColors(index), 4 / 255.0f).gradient;
            changed = true;
            regenerateColors(palette, index);
        }
        panel.help("The current colors are replaced if it is changed to the Gradient or the Wave.");
        changed |= paletteLevelPreset(panel, palette, index);
        panel.endCard();

        switch (level.source) {
            using enum ShdPaletteColorSource;
            case GRADIENT:
                changed |= paletteGradient(panel, palette, index);
                break;
            case WAVE:
                changed |= paletteWave(panel, palette, index);
                break;
            default:
                paletteColorList(app, panel, index);
                break;
        }
        // the reference of the level is still valid, because the levels are not added
        if (level.source != ShdPaletteColorSource::GRADIENT)
            changed |= paletteConversion(panel, palette, index);
        if (changed)
            app.getRequests().requestShader();
    }

    bool FnShader::palettePowers(SettingsPanel &panel, ShdPaletteLevel &level, const uint32_t maxCount) {
        bool changed = false;
        bool use = level.powerCount > 0;
        ImGui::BeginDisabled(maxCount == 0);
        if (panel.checkbox("Repeat with Powers", &use)) {
            level.powerBase = std::max(level.powerBase, 2u);
            level.powerCount = 0;
            for (uint32_t remained = Constants::Fractal::DEFAULT_PALETTE_POWER_RANGE / level.powerBase;
                 use && remained > 0; remained /= level.powerBase) {
                ++level.powerCount;
            }
            level.powerCount = use ? std::clamp(level.powerCount, 1u, maxCount) : 0;
            // the lower ones are not visible at all if it is opaque
            if (use && level.opacity == 1)
                level.opacity = Constants::Fractal::DEFAULT_PALETTE_OPACITY;
            changed = true;
        }
        ImGui::EndDisabled();
        panel.help("The same colors are repeated again, and the period is multiplied by the powers of the "
                   "Power Base.\n"
                   "The image has a similar structure of the colors at any scale of the iteration.");
        if (level.powerCount > 0) {
            int base = static_cast<int>(level.powerBase);
            if (panel.inputInt("Power Base", &base)) {
                level.powerBase = static_cast<uint32_t>(
                        std::clamp(base, 2, static_cast<int>(Constants::Fractal::MAX_PALETTE_PERIOD_RANGE)));
                changed = true;
            }
            int count = static_cast<int>(level.powerCount);
            if (panel.sliderInt("Power Count", &count, 1, static_cast<int>(maxCount), "%d",
                                ImGuiSliderFlags_AlwaysClamp)) {
                level.powerCount = static_cast<uint32_t>(count);
                changed = true;
            }
        }
        return changed;
    }

    bool FnShader::paletteLevelPreset(SettingsPanel &panel, ShdPaletteSettings &palette, const size_t level) {
        if (panel.button("Load Preset..."))
            ImGui::OpenPopup("##levelPreset");
        panel.help("Replaces the colors of this level with the lowest level of the preset.\n"
                   "The period, the powers and the opacity are not changed.\n"
                   "It is not loaded if all levels have more than 1,000,000 colors in total.");
        if (!ImGui::BeginPopup("##levelPreset"))
            return false;
        bool changed = false;
        ShdPalettePresets::forEach(ImGui::SeparatorText, [&](const auto &preset) {
            if (!ImGui::Selectable(preset.getName().data()))
                return;
            const ShdPaletteSettings source = preset.genPalette();
            const auto colors = source.getLevelColors(0);
            if (palette.colors.size() - palette.getLevelColorCount(level) + colors.size() >
                Constants::Fractal::MAX_PALETTE_LEN) {
                vkh::logger::log_err("Too many colors : {} is not loaded", preset.getName());
                return;
            }
            const ShdPaletteLevel &sourceLevel = source.levels.front();
            palette.levels[level].source = sourceLevel.source;
            palette.levels[level].gradient = sourceLevel.gradient;
            palette.levels[level].wave = sourceLevel.wave;
            palette.setLevelColors(level, colors);
            changed = true;
        });
        ImGui::EndPopup();
        return changed;
    }

    bool FnShader::paletteGradient(SettingsPanel &panel, ShdPaletteSettings &palette, const size_t level) {
        if (panel.isSearching())
            return false; // they depend on the selected level, so they are not available outside of the page
        ShdPaletteGradient &gradient = palette.levels[level].gradient;
        auto &keys = gradient.keys;
        static size_t selected = 0;
        selected = std::min(selected, keys.size() - 1);
        const bool removable = keys.size() > 2;
        const auto sort = [&] {
            const float position = keys[selected].position;
            const size_t order = std::ranges::count(keys.begin(), keys.begin() + static_cast<std::ptrdiff_t>(selected),
                                                    position, &ShdGradientKey::position);
            std::ranges::stable_sort(keys, {}, &ShdGradientKey::position);
            selected = static_cast<size_t>(std::ranges::lower_bound(keys, position, {}, &ShdGradientKey::position) -
                                           keys.begin()) + order;
        };

        if (!panel.beginCard("Gradient"))
            return false;
        bool changed = panel.dropdown("Color Space", &gradient.colorSpace);
        bool removed = false;

        ImGuiUtils::ColorBar("##gradient", {-FLT_MIN, Constants::UI::GRADIENT_BAR_HEIGHT},
                             [&](const float position) { return PaletteGenerator::getColor(gradient, position); });
        const ImVec2 barMin = ImGui::GetItemRectMin();
        const ImVec2 barMax = ImGui::GetItemRectMax();
        const float width = barMax.x - barMin.x;
        const float mouse = std::clamp((ImGui::GetIO().MousePos.x - barMin.x) / width, 0.0f, MAX_KEY_POSITION);
        const bool leftClicked = ImGui::IsItemClicked(ImGuiMouseButton_Left);
        const bool rightClicked = ImGui::IsItemClicked(ImGuiMouseButton_Right);
        if (leftClicked || rightClicked) {
            const auto nearest = std::ranges::min_element(
                    keys, {}, [mouse](const ShdGradientKey &key) { return std::abs(key.position - mouse); });
            const bool hit = std::abs(nearest->position - mouse) * width <= Constants::UI::GRADIENT_KEY_RADIUS;
            if (hit) {
                selected = static_cast<size_t>(nearest - keys.begin());
                removed = rightClicked && removable;
            } else if (leftClicked && keys.size() < Constants::Fractal::MAX_GRADIENT_KEYS) {
                const ShdGradientKey key = {.position = mouse, .color = PaletteGenerator::getColor(gradient, mouse)};
                selected = static_cast<size_t>(
                        keys.insert(std::ranges::upper_bound(keys, mouse, {}, &ShdGradientKey::position), key) -
                        keys.begin());
                changed = true;
            }
        } else if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
            keys[selected].position = mouse;
            sort();
            changed = true;
        }
        for (size_t i = 0; i < keys.size(); ++i) {
            const float x = barMin.x + keys[i].position * width;
            const ImVec2 center = {x, barMax.y - Constants::UI::GRADIENT_KEY_RADIUS};
            const glm::vec4 &color = keys[i].color;
            ImDrawList *draw = ImGui::GetWindowDrawList();
            draw->AddCircleFilled(center, Constants::UI::GRADIENT_KEY_RADIUS,
                                  ImGui::ColorConvertFloat4ToU32({color.r, color.g, color.b, 1}));
            draw->AddCircle(center, Constants::UI::GRADIENT_KEY_RADIUS,
                            i == selected ? Constants::UI::SELECTED_COLOR_HIGHLIGHT : IM_COL32_WHITE, 0,
                            Constants::UI::SELECTED_COLOR_THICKNESS);
        }
        panel.help("Drag the key to move it. Click the empty space to add a new key, and right click the key "
                   "to remove it.");

        ShdGradientKey &key = keys[selected];
        if (panel.sliderFloat("Position", &key.position, 0, MAX_KEY_POSITION, "%.3f", ImGuiSliderFlags_AlwaysClamp)) {
            sort();
            changed = true;
        }
        // the key can be moved by sorting
        changed |= panel.colorEdit4("Color", &keys[selected].color.r, ImGuiColorEditFlags_AlphaBar);
        changed |= panel.dropdown("Interpolation", &keys[selected].interpolation);
        panel.help("How the color is changed until the next key.");

        ImGui::BeginDisabled(!removable);
        removed |= panel.button("Remove Key") || (removable && ImGui::IsWindowFocused() && !ImGui::IsAnyItemActive() &&
                                                  ImGui::IsKeyPressed(ImGuiKey_Delete, false));
        ImGui::EndDisabled();
        if (removed) {
            keys.erase(keys.begin() + static_cast<std::ptrdiff_t>(selected));
            selected = std::min(selected, keys.size() - 1);
            changed = true;
        }
        ImGui::SameLine();
        if (panel.button("Even Spacing")) {
            for (size_t i = 0; i < keys.size(); ++i) {
                keys[i].position = static_cast<float>(i) / static_cast<float>(keys.size());
            }
            changed = true;
        }
        ImGui::SameLine();
        if (panel.button("Reverse")) {
            reverseKeys(keys);
            changed = true;
        }
        ImGui::SameLine();
        if (panel.button("Randomize..."))
            ImGui::OpenPopup("##randomize");
        changed |= paletteRandomPopup(panel, keys);
        panel.endCard();

        if (changed)
            regenerateColors(palette, level);
        return changed;
    }

    void FnShader::reverseKeys(std::vector<ShdGradientKey> &keys) {
        std::ranges::reverse(keys);
        const ShdGradientInterpolation first = keys.front().interpolation;
        for (size_t i = 0; i < keys.size(); ++i) {
            keys[i].position = keys[i].position > 0 ? std::min(1 - keys[i].position, MAX_KEY_POSITION) : 0;
            // it is about the space after the key, and the next key was the previous key
            keys[i].interpolation = i + 1 < keys.size() ? keys[i + 1].interpolation : first;
        }
        std::ranges::stable_sort(keys, {}, &ShdGradientKey::position);
    }

    bool FnShader::paletteRandomPopup(SettingsPanel &panel, std::vector<ShdGradientKey> &keys) {
        if (!ImGui::BeginPopup("##randomize"))
            return false;
        static PaletteGenerator::RandomKeys random;
        panel.sliderInt("Keys", &random.count, 2, Constants::Fractal::MAX_GRADIENT_KEYS, "%d",
                        ImGuiSliderFlags_AlwaysClamp);
        panel.sliderFloat2("Hue", &random.hue.x, 0, 360, "%.0f", ImGuiSliderFlags_AlwaysClamp);
        panel.help("The minimum and the maximum. It goes through the red if the minimum is greater.");
        panel.sliderFloat2("Saturation", &random.saturation.x, 0, 1, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        panel.sliderFloat2("Brightness", &random.brightness.x, 0, 1, "%.2f", ImGuiSliderFlags_AlwaysClamp);
        panel.checkbox("Even Spacing", &random.evenSpacing);
        panel.inputInt("Seed", &random.seed);
        const bool clicked = panel.button("Generate", ImVec2(-FLT_MIN, 0));
        if (clicked) {
            keys = PaletteGenerator::createRandomKeys(random);
            ++random.seed;
        }
        ImGui::EndPopup();
        return clicked;
    }

    bool FnShader::paletteWave(SettingsPanel &panel, ShdPaletteSettings &palette, const size_t level) {
        if (panel.isSearching())
            return false; // they depend on the selected level, so they are not available outside of the page
        ShdPaletteWave &wave = palette.levels[level].wave;
        if (!panel.beginCard("Wave"))
            return false;
        const auto colors = palette.getLevelColors(level);
        ImGuiUtils::ColorBar("##wave", {-FLT_MIN, Constants::UI::GRADIENT_BAR_HEIGHT},
                             [&](const float position) { return PaletteGenerator::getColor(colors, position); });
        bool changed = panel.sliderFloat3("Center", &wave.center.r, 0, 1, "%.2f");
        changed |= panel.sliderFloat3("Amplitude", &wave.amplitude.r, 0, 1, "%.2f");
        changed |= panel.sliderInt3("Frequency", &wave.frequency.r, 0, 16);
        changed |= panel.sliderFloat3("Phase", &wave.phase.r, 0, 1, "%.2f");
        panel.help("Color = Center + Amplitude * sin(2 * PI * (Frequency * Position + Phase))\n"
                   "The values are for the red, the green, and the blue.");
        panel.endCard();
        if (changed)
            regenerateColors(palette, level);
        return changed;
    }

    bool FnShader::paletteConversion(SettingsPanel &panel, ShdPaletteSettings &palette, const size_t level) {
        static float tolerance = 4;
        const bool clicked = panel.button("Convert to Gradient", ImVec2(-FLT_MIN, 0));
        if (clicked) {
            auto [gradient, error] = PaletteGenerator::toGradient(palette.getLevelColors(level), tolerance / 255);
            vkh::logger::log("Converted to gradient : {} keys, maximum error {:.1f} / 255", gradient.keys.size(),
                             error * 255);
            palette.levels[level].gradient = std::move(gradient);
            palette.levels[level].source = ShdPaletteColorSource::GRADIENT;
            regenerateColors(palette, level);
        }
        panel.sliderFloat("Tolerance", &tolerance, 1, 32, "%.0f", ImGuiSliderFlags_AlwaysClamp);
        panel.help("The maximum error of the color, 255 is the full brightness.\n"
                   "The noise of the colors is lost if it requires more than 64 keys.");
        return clicked;
    }

    void FnShader::regenerateColors(ShdPaletteSettings &palette, const size_t level) {
        if (const auto colors = PaletteGenerator::createColors(palette.levels[level]); !colors.empty())
            palette.setLevelColors(level, colors);
    }

    void FnShader::paletteColorList(RFF2 &app, SettingsPanel &panel, const size_t level) {
        if (panel.isSearching())
            return; // they depend on the selected level, so they are not available outside of the page
        ShdPaletteSettings &palette = app.getSettings().shader.palette;
        if (!panel.beginCard("Colors"))
            return;
        const std::span<glm::vec4> colors = std::span(palette.colors)
                                                    .subspan(palette.levels[level].colorOffset,
                                                             palette.getLevelColorCount(level));
        static size_t lastLevel = level;
        static int selected = -1;
        static int selectRequest = -1;
        static int page = 0;
        // the span is not available after the colors are replaced
        std::optional<std::vector<glm::vec4>> replaced;

        if (lastLevel != level) {
            lastLevel = level;
            selected = -1;
            page = 0;
        }
        if (selected >= 0)
            selected = std::clamp(selected, 0, static_cast<int>(colors.size()) - 1);

        const bool addCheck = palette.colors.size() < Constants::Fractal::MAX_PALETTE_LEN;
        const bool removeCheck = selected != -1 && colors.size() > 1;
        const bool clearCheck = colors.size() > 1;

        if (ImGui::BeginTable("##table", 3, ImGuiTableFlags_SizingStretchSame)) {
            ImGui::TableNextColumn();
            if (!addCheck) {
                ImGui::BeginDisabled();
            }

            if (panel.button("Add", ImVec2(-FLT_MIN, 0))) {
                replaced = std::vector(colors.begin(), colors.end());
                replaced->emplace_back(1, 1, 1, 1);
                page = (static_cast<int>(replaced->size()) - 1) / Constants::UI::LIST_ELEMENTS_PER_PAGE;
                selectRequest = static_cast<int>(replaced->size()) - 1;
            }
            if (!addCheck) {
                ImGui::EndDisabled();
            }
            ImGui::TableNextColumn();
            if (!removeCheck) {
                ImGui::BeginDisabled();
            }


            if (panel.button("Remove", ImVec2(-FLT_MIN, 0))) {
                replaced = std::vector(colors.begin(), colors.end());
                replaced->erase(replaced->begin() + selected);

                if (selected >= replaced->size())
                    selectRequest = static_cast<int>(replaced->size()) - 1;
            }

            if (!removeCheck) {
                ImGui::EndDisabled();
            }
            ImGui::TableNextColumn();
            if (!clearCheck) {
                ImGui::BeginDisabled();
            }


            if (panel.button("Clear", ImVec2(-FLT_MIN, 0))) {
                replaced = {{1, 1, 1, 1}};
                selectRequest = 0;
            }
            if (!clearCheck) {
                ImGui::EndDisabled();
            }

            ImGui::EndTable();
        }

        const int pageCount = (static_cast<int>(colors.size()) - 1) / Constants::UI::LIST_ELEMENTS_PER_PAGE + 1;

        if (ImGui::ArrowButton("##prev", ImGuiDir_Left)) {
            if (ImGui::GetIO().KeyCtrl) {
                page -= 10;
            } else {
                --page;
            }
        }
        ImGui::SameLine();
        panel.text("Page %d / %d", page + 1, pageCount);
        ImGui::SameLine();

        if (ImGui::ArrowButton("##next", ImGuiDir_Right)) {
            if (ImGui::GetIO().KeyCtrl) {
                page += 10;
            } else {
                ++page;
            }
        }
        page = std::clamp(page, 0, pageCount - 1);

        int jump = page + 1;

        ImGui::SameLine();
        ImGui::SetNextItemWidth(100);
        if (ImGui::InputInt("##page", &jump, 0, 0)) {
            jump = std::clamp(jump, 1, pageCount);
            page = jump - 1;
        }

        if (!panel.isSearching())
            ImGui::Spacing();

        panel.beginScroll("##ColorList", ImVec2(-FLT_MIN, Constants::UI::LIST_HEIGHT));

        const int begin = page * Constants::UI::LIST_ELEMENTS_PER_PAGE;
        const int end = std::min(begin + Constants::UI::LIST_ELEMENTS_PER_PAGE, static_cast<int>(colors.size()));

        if (selectRequest >= 0) {
            selected = -1;
        }
        if (ImGui::BeginTable("##ColorTable", 4, ImGuiTableFlags_SizingStretchSame)) {
            for (int i = begin; i < end; ++i) {
                ImGui::TableNextColumn();
                ImGui::PushID(i);

                glm::vec4 &col = colors[i];

                std::array colRaw = {col.r, col.g, col.b};
                if (ImGui::ColorEdit3("##color", colRaw.data(),
                                      ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel)) {

                    col = {colRaw[0], colRaw[1], colRaw[2], 1};
                    app.getRequests().requestShader();
                                      }

                if (ImGui::IsItemClicked())
                    selected = i;

                if (selectRequest == i) {
                    selected = selectRequest;
                    selectRequest = -1;
                    ImGui::SetScrollHereY(0.5f);
                }

                if (selected == i) {

                    ImDrawList *draw = ImGui::GetWindowDrawList();
                    draw->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), Constants::UI::SELECTED_COLOR_HIGHLIGHT,
                                  0.0f, 0, Constants::UI::SELECTED_COLOR_THICKNESS);
                }

                ImGui::SameLine();
                panel.text("%d", i + 1);

                ImGui::PopID();
            }
            ImGui::EndTable();
        }

        ImGui::EndChild();
        panel.endCard();
        if (replaced) {
            palette.setLevelColors(level, *replaced);
            app.getRequests().requestShader();
        }
    }

    void FnShader::autoIntervalUsage(RFF2 &app, SettingsPanel &panel, ShdAutoIntervalSettings &autoInterval,
                                     const char *label, const char *description) {
        if (panel.checkbox(label, &autoInterval.use)) {
            app.getRequests().requestShader();
        }
        panel.help(description);
    }

    void FnShader::autoIntervalCycles(RFF2 &app, SettingsPanel &panel, const char *label, double &cycles) {
        if (panel.inputDouble(label, &cycles)) {
            cycles = std::clamp(cycles, Constants::Fractal::MIN_AUTO_INTERVAL_CYCLES,
                                Constants::Fractal::MAX_AUTO_INTERVAL_CYCLES);
            app.getRequests().requestShader();
        }
        panel.help("How many times it is repeated from the minimum to the maximum iteration.\n"
                   "It can be different if the interval is limited by the options below.");
    }

    void FnShader::autoIntervalLimits(RFF2 &app, SettingsPanel &panel, ShdAutoIntervalSettings &autoInterval,
                                      const char *minDescription, const char *maxDescription) {
        auto &[use, minLogInterval, maxLogInterval] = autoInterval;

        if (panel.inputDouble("Min Log Interval", &minLogInterval)) {
            minLogInterval = std::clamp(minLogInterval, -Constants::Fractal::MAX_LOG_INTERVAL, maxLogInterval);
            app.getRequests().requestShader();
        }
        panel.help(minDescription);

        if (panel.inputDouble("Max Log Interval", &maxLogInterval)) {
            maxLogInterval = std::clamp(maxLogInterval, minLogInterval, Constants::Fractal::MAX_LOG_INTERVAL);
            app.getRequests().requestShader();
        }
        panel.help(maxDescription);
    }

    void FnShader::autoIntervalCurrent(const RFF2 &app, SettingsPanel &panel, const char *label,
                                       const ModularChannel channel) {
        if (const double length = app.getAutoIntervalLength(channel); length > 0)
            panel.text("%s : %.6g (log %.4f)", label, length, std::log10(length));
    }
} // namespace merutilm::rff2
