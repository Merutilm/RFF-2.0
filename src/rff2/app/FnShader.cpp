//
// Created by Merutilm on 2025-05-16.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#include "FnShader.hpp"
#include "../util/ImGuiUtils.hpp"
#include "imgui.h"

#include "../io/KFRColorLoader.hpp"

namespace merutilm::rff2 {

    void FnShader::palette(RFF2 &app) {

        ImGuiUtils::BeginSettings("Palette");

        auto &[colors, interiorColor, iterationColoring, singleIterationColoring, iterationInterval, offsetRatio,
               animationSpeed, autoInterval, intervalCycles, equalize, trimRatio] = app.getSettings().shader.palette;

        // the callbacks of this frame must be paired even if the checkbox is changed
        const bool intervalDisabled = autoInterval.use;
        if (intervalDisabled)
            ImGui::BeginDisabled();
        if (ImGui::DragFloat("Iteration Interval", &iterationInterval, Constants::UI::UNLIMITED_DRAG_SPEED,
                             Constants::UI::UNLIMITED_MIN_DRAG_SCALAR, Constants::UI::UNLIMITED_MAX_DRAG,
                             Constants::UI::UNLIMITED_FMT_DRAG, ImGuiSliderFlags_Logarithmic)) {
            iterationInterval = std::max(iterationInterval, FLT_MIN);
            app.getRequests().requestShader();
        }
        if (intervalDisabled)
            ImGui::EndDisabled();
        ImGuiUtils::HelpMarker("Required iterations for the palette to cycle once");

        autoIntervalUsage(app, autoInterval, "Auto Iteration Interval",
                          "Uses the difference between the minimum and the maximum iteration of the image as the "
                          "Iteration Interval.\n"
                          "The palette starts from the minimum iteration, and it is updated while rendering.");

        if (autoInterval.use) {
            if (ImGui::Checkbox("Equalize Colors", &equalize)) {
                app.getRequests().requestShader();
            }
            ImGuiUtils::HelpMarker("The color is determined by the rank of the iteration in the image, so all colors "
                                   "have a similar area.\n"
                                   "The gap of the colors is not proportional to the iteration.");
            autoIntervalCycles(app, "Interval Cycles", intervalCycles);

            if (equalize) {
                autoIntervalLimits(app, autoInterval,
                                   "Sets the log scale of the minimum iterations for the palette to cycle once.\n"
                                   "Only a part of the palette is used if the difference of the iterations is too "
                                   "small.",
                                   "Sets the log scale of the maximum iterations for the palette to cycle once.\n"
                                   "Decrease this if the color hardly changes where only a few pixels exist. "
                                   "The palette can be repeated more than the Interval Cycles.\n"
                                   "The color is proportional to the iteration if it is same as the minimum.");
            } else {
                float trimPercent = trimRatio * 100;
                if (ImGui::SliderFloat("Trim Ratio", &trimPercent, 0,
                                       Constants::Fractal::MAX_PALETTE_TRIM_RATIO * 100, "%.1f%%",
                                       ImGuiSliderFlags_AlwaysClamp)) {
                    trimRatio = trimPercent / 100;
                    app.getRequests().requestShader();
                }
                ImGuiUtils::HelpMarker("The lowest and the highest pixels are ignored by the interval.\n"
                                       "Increase this if a few pixels make the image almost monochrome.");
                autoIntervalLimits(app, autoInterval);
                autoIntervalCurrent(app, "Current Interval", ModularChannel::PALETTE);
            }
        }

        ImGuiUtils::BeginSettings("Colors");
        static int selected = -1;
        static int selectRequest = -1;
        static int page = 0;

        if (selected >= 0)
            selected = std::clamp(selected, 0, static_cast<int>(colors.size()) - 1);

        const bool addCheck = colors.size() < Constants::Fractal::MAX_PALETTE_LEN;
        const bool removeCheck = selected != -1 && colors.size() > 1;
        const bool clearCheck = colors.size() > 1;

        if (ImGui::BeginTable("##table", 3)) {
            ImGui::TableNextColumn();
            if (!addCheck) {
                ImGui::BeginDisabled();
            }

            if (ImGui::Button("Add", ImVec2(-FLT_MIN, 0))) {
                colors.emplace_back(1, 1, 1, 1);
                page = (static_cast<int>(colors.size()) - 1) / Constants::UI::LIST_ELEMENTS_PER_PAGE;
                selectRequest = static_cast<int>(colors.size()) - 1;
                app.getRequests().requestShader();
            }
            if (!addCheck) {
                ImGui::EndDisabled();
            }
            ImGui::TableNextColumn();
            if (!removeCheck) {
                ImGui::BeginDisabled();
            }


            if (ImGui::Button("Remove", ImVec2(-FLT_MIN, 0))) {
                colors.erase(colors.begin() + selected);
                app.getRequests().requestShader();

                if (selected >= colors.size())
                    selectRequest = static_cast<int>(colors.size()) - 1;
            }

            if (!removeCheck) {
                ImGui::EndDisabled();
            }
            ImGui::TableNextColumn();
            if (!clearCheck) {
                ImGui::BeginDisabled();
            }


            if (ImGui::Button("Clear", ImVec2(-FLT_MIN, 0))) {
                colors.clear();
                colors.emplace_back(1, 1, 1, 1);
                selectRequest = 0;
                app.getRequests().requestShader();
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
        ImGui::Text("Page %d / %d", page + 1, pageCount);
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

        ImGui::Separator();

        ImGuiUtils::BeginSmoothScrollableChild("##ColorList", ImVec2(-FLT_MIN, Constants::UI::LIST_HEIGHT));

        const int begin = page * Constants::UI::LIST_ELEMENTS_PER_PAGE;
        const int end = std::min(begin + Constants::UI::LIST_ELEMENTS_PER_PAGE, static_cast<int>(colors.size()));

        if (selectRequest >= 0) {
            selected = -1;
        }
        if (ImGui::BeginTable("##ColorTable", 4)) {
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
                ImGui::Text("%d", i + 1);

                ImGui::PopID();
            }
            ImGui::EndTable();
        }

        ImGui::EndChild();
        ImGuiUtils::EndSettings();

        std::array interiorRaw = {interiorColor.r, interiorColor.g, interiorColor.b};
        if (ImGui::ColorEdit3("Interior Color", interiorRaw.data(),
                                ImGuiColorEditFlags_NoInputs)) {
            interiorColor = {interiorRaw[0], interiorRaw[1], interiorRaw[2], 1};
            app.getRequests().requestShader();
        }

        if (ImGui::Button("Load KFR Palette", ImVec2(-FLT_MIN, 0))) {
            const auto loaded = KFRColorLoader::loadPaletteSettings();
            if (loaded.empty()) {
                vkh::logger::log_err("No colors found");
            } else {
                app.getSettings().shader.palette.colors = loaded;
                app.getRequests().requestShader();
            }
        }


        if (ImGui::SliderFloat("Offset Ratio", &offsetRatio, 0.0f, 1.0f)) {
            offsetRatio = std::clamp(offsetRatio, 0.0f, 1.0f);
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("Start offset ratio of cycling palette.");


        if (ImGui::DragFloat("Animation Speed", &animationSpeed, Constants::UI::UNLIMITED_DRAG_SPEED,
                             Constants::UI::UNLIMITED_MIN_DRAG_ANIM, Constants::UI::UNLIMITED_MAX_DRAG,
                             Constants::UI::UNLIMITED_FMT_DRAG, ImGuiSliderFlags_Logarithmic)) {
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("Color Animation Speed, The colors' offset(iterations) per second.");


        if (ImGuiUtils::Dropdown("Iteration Coloring", &iterationColoring)) {
            app.getRequests().requestShader();
        }

        if (ImGuiUtils::Dropdown("Single Iteration Coloring", &singleIterationColoring)) {
            app.getRequests().requestShader();
        }
        ImGuiUtils::EndSettings();
    }
    void FnShader::stripe(RFF2 &app) {

        ImGuiUtils::BeginSettings("Stripe");
        auto &[stripeType, firstInterval, secondInterval, opacity, offset, animationSpeed, iterationColoring,
               autoInterval, firstIntervalCycles, secondIntervalCycles] = app.getSettings().shader.stripe;

        if (ImGuiUtils::Dropdown("Stripe Type", &stripeType)) {
            app.getRequests().requestShader();
        }

        // the callbacks of this frame must be paired even if the checkbox is changed
        const bool intervalDisabled = autoInterval.use;
        if (intervalDisabled)
            ImGui::BeginDisabled();
        if (ImGui::DragFloat("Interval 1", &firstInterval, Constants::UI::UNLIMITED_DRAG_SPEED,
                             Constants::UI::UNLIMITED_MIN_DRAG_SCALAR, Constants::UI::UNLIMITED_MAX_DRAG,
                             Constants::UI::UNLIMITED_FMT_DRAG, ImGuiSliderFlags_Logarithmic)) {
            firstInterval = std::max(firstInterval, FLT_MIN);
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("Sets the first Stripe Interval");


        if (ImGui::DragFloat("Interval 2", &secondInterval, Constants::UI::UNLIMITED_DRAG_SPEED,
                             Constants::UI::UNLIMITED_MIN_DRAG_SCALAR, Constants::UI::UNLIMITED_MAX_DRAG,
                             Constants::UI::UNLIMITED_FMT_DRAG, ImGuiSliderFlags_Logarithmic)) {
            secondInterval = std::max(secondInterval, FLT_MIN);
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("Sets the second Stripe Interval");
        if (intervalDisabled)
            ImGui::EndDisabled();

        autoIntervalUsage(app, autoInterval, "Auto Stripe Interval",
                          "Uses the difference between the minimum and the maximum iteration of the image as the "
                          "Interval 1 and 2.\n"
                          "The stripe starts from the minimum iteration, and it is updated while rendering.");

        if (autoInterval.use) {
            autoIntervalCycles(app, "Interval 1 Cycles", firstIntervalCycles);
            autoIntervalCycles(app, "Interval 2 Cycles", secondIntervalCycles);
            autoIntervalLimits(app, autoInterval);
            autoIntervalCurrent(app, "Current Interval 1", ModularChannel::STRIPE1);
            autoIntervalCurrent(app, "Current Interval 2", ModularChannel::STRIPE2);
        }

        if (ImGui::SliderFloat("Opacity", &opacity, 0.0f, 1.0f)) {
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("Sets the opacity of stripes.");


        if (ImGui::DragFloat("Offset", &offset, Constants::UI::UNLIMITED_DRAG_SPEED,
                             Constants::UI::UNLIMITED_MIN_DRAG_SCALAR, Constants::UI::UNLIMITED_MAX_DRAG,
                             Constants::UI::UNLIMITED_FMT_DRAG, ImGuiSliderFlags_Logarithmic)) {
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("Start offset iteration of stripes.");

        if (ImGui::DragFloat("Animation Speed", &animationSpeed, Constants::UI::UNLIMITED_DRAG_SPEED,
                             Constants::UI::UNLIMITED_MIN_DRAG_ANIM, Constants::UI::UNLIMITED_MAX_DRAG,
                             Constants::UI::UNLIMITED_FMT_DRAG, ImGuiSliderFlags_Logarithmic)) {
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("Sets the stripe animation speed.");
        if (ImGuiUtils::Dropdown("Iteration Coloring", &iterationColoring)) {
            app.getRequests().requestShader();
        }
        ImGuiUtils::EndSettings();
    }
    void FnShader::surface(RFF2 &app) {

        ImGuiUtils::BeginSettings("Surface");
        auto &[depth, shadowBrightness, shadowOpacity, lightZenith, lightAzimuth, lightSharpness, lightStrength,
               distortionStrength, reflectionRatio, refractionRatio, waveFrequency, waveOffset, waveSpeed,
               waveStrength, autoInterval] = app.getSettings().shader.surface;


        if (ImGui::DragFloat("Depth", &depth, Constants::UI::DRAG_SPEED_SLOPE, Constants::UI::MIN_DRAG_SLOPE,
                             Constants::UI::MAX_DRAG_SLOPE, Constants::UI::FMT_SLOPE, ImGuiSliderFlags_Logarithmic)) {
            app.getRequests().requestShader();
        }

        autoIntervalUsage(app, autoInterval, "Auto Depth Scale",
                          "Divides the slope by the difference between the minimum and the maximum iteration of the "
                          "image.\n"
                          "The height of the whole image is always the same as Depth, regardless of the zoom.");

        if (autoInterval.use) {
            autoIntervalLimits(app, autoInterval);
            autoIntervalCurrent(app, "Current Divisor", ModularChannel::SLOPE);
        }
        if (ImGui::SliderFloat("Shadow Brightness", &shadowBrightness, 0, 1)) {
            app.getRequests().requestShader();
        }
        if (ImGui::SliderFloat("Shadow Opacity", &shadowOpacity, 0, 1)) {
            app.getRequests().requestShader();
        }
        ImGui::Separator();

        if (ImGui::SliderFloat("Light Zenith", &lightZenith, 0, 360)) {
            app.getRequests().requestShader();
        }
        if (ImGui::SliderFloat("Light Azimuth", &lightAzimuth, 0, 360)) {
            app.getRequests().requestShader();
        }
        if (ImGui::SliderFloat("Light Sharpness", &lightSharpness, 1, 256)) {
            app.getRequests().requestShader();
        }
        if (ImGui::SliderFloat("Light Strength", &lightStrength, 0, 2)) {
            app.getRequests().requestShader();
        }

        ImGui::Separator();

        if (ImGui::SliderFloat("Distortion Strength", &distortionStrength, 0, 1)) {
            app.getRequests().requestShader();
        }
        if (ImGui::SliderFloat("Reflection Ratio", &reflectionRatio, 0, 1)) {
            app.getRequests().requestShader();
        }
        if (ImGui::SliderFloat("Refraction Ratio", &refractionRatio, 1, 3)) {
            app.getRequests().requestShader();
        }
        ImGui::Separator();

        if (ImGui::SliderFloat("Wave Frequency", &waveFrequency, 0.1f, 2)) {
            app.getRequests().requestShader();
        }
        std::array wo = {waveOffset.x, waveOffset.y};
        if (ImGui::SliderFloat2("Wave Offset", wo.data(), 0, 1)) {
            waveOffset = {wo[0], wo[1]};
            app.getRequests().requestShader();
        }
        if (ImGui::SliderFloat("Wave Speed", &waveSpeed, 0, 4)) {
            app.getRequests().requestShader();
        }
        if (ImGui::SliderFloat("Wave Strength", &waveStrength, 0, 4)) {
            app.getRequests().requestShader();
        }
        ImGuiUtils::EndSettings();
    }
    void FnShader::color(RFF2 &app) {

        ImGuiUtils::BeginSettings("Color");
        auto &[gamma, exposure, hue, saturation, brightness, contrast] = app.getSettings().shader.color;

        if (ImGui::SliderFloat("Gamma", &gamma, 0.5f, 1.5f)) {
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("Sets the gamma.");
        if (ImGui::SliderFloat("Exposure", &exposure, -1, 1)) {
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("Sets the exposure.");
        if (ImGui::SliderFloat("Hue", &hue, 0, 1)) {
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("Sets the hue.");
        if (ImGui::SliderFloat("Saturation", &saturation, -1, 1)) {
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("Sets the saturation.");
        if (ImGui::SliderFloat("Brightness", &brightness, -1, 1)) {
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("Sets the brightness.");
        if (ImGui::SliderFloat("Contrast", &contrast, -1, 1)) {
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("Sets the contrast.");
        ImGuiUtils::EndSettings();
    }
    void FnShader::fog(RFF2 &app) {

        ImGuiUtils::BeginSettings("Fog");
        auto &[radius, opacity] = app.getSettings().shader.fog;

        if (ImGui::SliderFloat("Radius", &radius, 0, 1)) {
            radius = std::clamp(radius, 0.0f, 1.0f);
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("Sets the radius of the fog.");
        if (ImGui::SliderFloat("Opacity", &opacity, 0, 1)) {
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("Sets the opacity of the fog.");
        ImGuiUtils::EndSettings();
    }

    void FnShader::bloom(RFF2 &app) {

        ImGuiUtils::BeginSettings("Bloom");
        auto &[threshold, radius, softness, intensity] = app.getSettings().shader.bloom;

        if (ImGui::SliderFloat("Threshold", &threshold, 0, 1)) {
            threshold = std::clamp(threshold, 0.0f, 1.0f);
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("Sets the threshold of the bloom.");
        if (ImGui::SliderFloat("Radius", &radius, 0, 1)) {
            radius = std::clamp(radius, 0.0f, 1.0f);
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("Sets the radius of the bloom.");
        if (ImGui::SliderFloat("Softness", &softness, 0, 1)) {
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("Sets the softness of the bloom.");
        if (ImGui::SliderFloat("Intensity", &intensity, 0, 1)) {
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("Sets the intensity of the bloom.");
        ImGuiUtils::EndSettings();
    }
    void FnShader::noiseReduction(RFF2 &app) {

        ImGuiUtils::BeginSettings("Noise Reduction");
        auto &[use, similarCountThreshold, differenceThreshold] = app.getSettings().shader.noiseReduction;

        if (ImGui::Checkbox("Use", &use)) {
            app.getRequests().requestShader();
        }
        constexpr uint32_t min = 0;
        constexpr uint32_t max = 8;
        if (ImGui::SliderScalar("Similar Pixel Count Threshold", ImGuiDataType_U32, &similarCountThreshold, &min,
                                &max)) {
            similarCountThreshold = std::clamp(similarCountThreshold, min, max);
            app.getRequests().requestShader();
        }
        if (ImGui::SliderFloat("Difference Threshold", &differenceThreshold, 0, 1)) {
            app.getRequests().requestShader();
        }
        ImGuiUtils::EndSettings();
    }
#ifdef USE_EXPERIMENTAL_3D
    void FnShader::fractal3D(RFF2 &app) {


        ImGuiUtils::BeginSettings("3D  (Wow epic)");
        auto &[use, altitude, rotation, distance, baseIteration, divisor] = app.getSettings().shader.fractal3D;

        ImGui::Checkbox("Use", &use);

        if (ImGui::SliderFloat("Altitude", &altitude, 5, 89.99f)) {
            app.getRequests().requestShader();
        }

        if (ImGui::SliderFloat("Rotation", &rotation, 0, 360)) {
            app.getRequests().requestShader();
        }

        if (ImGui::SliderFloat("Distance", &distance, 0.2f, 2.0f)) {
            app.getRequests().requestShader();
        }


        if (ImGui::DragFloat("Base Iteration", &baseIteration, Constants::UI::UNLIMITED_DRAG_SPEED,
                             Constants::UI::UNLIMITED_MIN_DRAG_SCALAR, Constants::UI::UNLIMITED_MAX_DRAG,
                             Constants::UI::UNLIMITED_FMT_DRAG, ImGuiSliderFlags_Logarithmic)) {
            app.getRequests().requestShader();
        }


        if (ImGui::DragFloat("Depth Divisor", &divisor, Constants::UI::UNLIMITED_DRAG_SPEED,
                             Constants::UI::UNLIMITED_MIN_DRAG_SCALAR, Constants::UI::UNLIMITED_MAX_DRAG,
                             Constants::UI::UNLIMITED_FMT_DRAG, ImGuiSliderFlags_Logarithmic)) {
            divisor = std::max(divisor, FLT_MIN);
            app.getRequests().requestShader();
        }
        ImGuiUtils::EndSettings();
    }
#endif

    void FnShader::autoIntervalUsage(RFF2 &app, ShdAutoIntervalSettings &autoInterval, const char *label,
                                     const char *description) {
        if (ImGui::Checkbox(label, &autoInterval.use)) {
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker(description);
    }

    void FnShader::autoIntervalCycles(RFF2 &app, const char *label, double &cycles) {
        if (ImGui::InputDouble(label, &cycles)) {
            cycles = std::clamp(cycles, Constants::Fractal::MIN_AUTO_INTERVAL_CYCLES,
                                Constants::Fractal::MAX_AUTO_INTERVAL_CYCLES);
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker("How many times it is repeated from the minimum to the maximum iteration.\n"
                               "It can be different if the interval is limited by the options below.");
    }

    void FnShader::autoIntervalLimits(RFF2 &app, ShdAutoIntervalSettings &autoInterval, const char *minDescription,
                                      const char *maxDescription) {
        auto &[use, minLogInterval, maxLogInterval] = autoInterval;

        if (ImGui::InputDouble("Min Log Interval", &minLogInterval)) {
            minLogInterval = std::clamp(minLogInterval, -Constants::Fractal::MAX_LOG_INTERVAL, maxLogInterval);
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker(minDescription);

        if (ImGui::InputDouble("Max Log Interval", &maxLogInterval)) {
            maxLogInterval = std::clamp(maxLogInterval, minLogInterval, Constants::Fractal::MAX_LOG_INTERVAL);
            app.getRequests().requestShader();
        }
        ImGuiUtils::HelpMarker(maxDescription);
    }

    void FnShader::autoIntervalCurrent(const RFF2 &app, const char *label, const ModularChannel channel) {
        if (const double length = app.getAutoIntervalLength(channel); length > 0)
            ImGui::Text("%s : %.6g (log %.4f)", label, length, std::log10(length));
    }
} // namespace merutilm::rff2
