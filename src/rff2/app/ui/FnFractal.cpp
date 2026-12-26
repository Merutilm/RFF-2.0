//
// Created by Merutilm on 2025-05-14.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#include "FnFractal.hpp"

#include "../../algorithm/Perturbator.h"
#include "../RFF2.hpp"
#include "FnExplore.hpp"
#include "FnPreset.hpp"
#include "SettingsPanel.hpp"
#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"

namespace merutilm::rff2 {

    void FnFractal::reference(RFF2 &app, SettingsPanel &panel) {

        auto &frt = app.getSettings().fractal;

        if (!panel.beginCard("Reference", [] { return false; }))
            return;
        FnPreset::compression(app, panel);
        FnPreset::synchronization(app, panel);
        panel.checkbox("Use Fixed Precision", &frt.reference.useFixedPrecision);
        if (frt.reference.useFixedPrecision &&
            panel.inputScalar("Fixed Precision", ImGuiDataType_S64, &frt.reference.fixedPrecisionNeg)) {
            frt.reference.fixedPrecisionNeg = std::max(static_cast<int64_t>(1), frt.reference.fixedPrecisionNeg);
        }
        if (panel.inputScalar("Partition Size", ImGuiDataType_U32, &frt.reference.partitionSize)) {
            frt.reference.partitionSize = std::max(frt.reference.partitionSize, static_cast<uint32_t>(128));
        }
        panel.help("the interval between checkpoints, stored with arbitrary precision, used to find a "
                   "nucleus that matches the current period.");
        panel.inputScalar("Compression Min Size", ImGuiDataType_U32, &frt.reference.compression.minCompressSize);
        panel.help("When compressing references, sets the minimum amount of references to compress at one time.\n"
                   "Reference compression slows down the calculation but frees up memory space.\n"
                   "If enabled, Generating MP-Approximation Table also use compression and acceleration if possible.\n"
                   "Depending on the reference orbit, memory usage may the same or decrease compared to when it is "
                   "unused.\n"
                   "set 0 to disable.");


        panel.inputScalar("Compression Threshold", ImGuiDataType_U8,
                          &frt.reference.compression.compressionThresholdPower);
        panel.help("When compressing references, sets the negative exponents of ten of minimum error to be considered "
                   "equal.\n"
                   "Reference compression slows down the calculation but frees up memory space.\n"
                   "If enabled, Generating MP-Approximation Table also use compression and acceleration if possible.\n"
                   "Depending on the reference orbit, memory usage may the same or decrease compared to when it is "
                   "unused.\n"
                   "set 0 to disable.");

        if (panel.inputScalar("Sync Interval", ImGuiDataType_U32,
                              &frt.reference.sync.referenceSynchronizationInterval)) {
            frt.reference.sync.referenceSynchronizationInterval =
                    std::max(frt.reference.sync.referenceSynchronizationInterval, 1u);
        }
        panel.help("Sets the synchronization interval between the reference array\n"
                   "and arbitrary-precision operation when calculating references. When the value is small,\n"
                   "it guarantees high quality but is slow because the synchronization happens every iterations.\n"
                   "when the value is high, resulting lower quality but is faster. single-precision reference "
                   "synchronization interval is divided by 4.  set 1 to fully sync.");

        panel.inputScalar("Sync Radius", ImGuiDataType_U8, &frt.reference.sync.referenceSynchronizationRadiusPower);
        panel.help("If only the Reference Synchronization Interval is set,\n"
                   "when the periodic point is reached and it is not a multiple of its value,\n"
                   "the calculation will be resulted so weird due to significant mismatch with\n"
                   "arbitrary-precision operations caused by precision loss. This setting determines within the "
                   "radius : \n"
                   "10^(-value) from the origin to be considered the periodic point.\n"
                   "set 0 to fully sync.");

        panel.checkbox("Parallel Calculation", &frt.reference.useParallelRefCalculation);
        panel.help("Sets whether or not the reference calculation should be parallel.\n"
                   "It is effective for deep-zoom.");
        panel.endCard();
    }
    void FnFractal::iterations(RFF2 &app, SettingsPanel &panel) {

        if (!panel.beginCard("Iterations"))
            return;

        auto &calc = app.getSettings().fractal;
        automaticIterations(app, panel);
        ImGui::BeginDisabled(calc.perturbation.autoMaxIteration);
        panel.inputDouble("Log Max Iteration", &calc.perturbation.logMaxIteration);
        ImGui::EndDisabled();
        panel.help("Set the logarithm of maximum iteration. It is disabled when Auto iteration is enabled.");


        ImGui::BeginDisabled(!calc.perturbation.autoMaxIteration);
        panel.inputScalar("Auto Iteration Multiplier", ImGuiDataType_U16, &calc.perturbation.autoIterationMultiplier);
        ImGui::EndDisabled();
        panel.help("Set auto iteration multiplier. It is disabled when Auto iteration is disabled.");

        if (panel.inputFloat("Bailout", &calc.general.bailout)) {
            calc.general.bailout = std::clamp(calc.general.bailout, 2.001f, 32767.f);
        }
        panel.help("Sets The Bailout radius");


        panel.inputScalar("Interior Detection", ImGuiDataType_U8, &calc.perturbation.interiorDetectRadiusPower);
        panel.help("Set the interior detection threshold. It calculates the distance between the "
                   "previous and current z at the periodic point.\n"
                   "if the distance is smaller than \"10^-value\", this pixel is set to interior and "
                   "all subsequent iterations are skipped. Set 0 to disable it.");

        panel.checkbox("Smooth Iteration", &calc.perturbation.smoothIteration);
        panel.help("Sets smooth iterations.");

        absoluteIterationMode(app, panel);
        panel.endCard();
    }

    void FnFractal::mpa(RFF2 &app, SettingsPanel &panel) {

        if (!panel.beginCard("MP-Approximation"))
            return;
        auto &[minSkipReference, maxMultiplierBetweenLevel, epsilonPower] = app.getSettings().fractal.mpa;

        FnPreset::approximation(app, panel);
        if (panel.inputScalar("Min Skip Reference", ImGuiDataType_U16, &minSkipReference)) {
            minSkipReference = std::max(minSkipReference, static_cast<uint16_t>(4));
        }
        panel.help("Set minimum skipping reference iteration when creating a table.");

        if (panel.inputScalar("Max Level Multiplier", ImGuiDataType_U8, &maxMultiplierBetweenLevel)) {
            maxMultiplierBetweenLevel = std::max(maxMultiplierBetweenLevel, static_cast<uint8_t>(2));
        }
        panel.help("Set maximum multiplier between adjacent skipping levels.\n"
                   "This means the maximum multiplier of two adjacent periods for the new period that inserts between "
                   "them,\n"
                   "So the multiplier between the two periods may in the worst case be the square of this.");

        if (panel.inputFloat("Precision Level", &epsilonPower)) {
            epsilonPower = std::clamp(epsilonPower, -15.f, -1.f);
        }
        panel.help("Set the precision level based on powers of ten (epsilon).\n"
                   "Useful for glitch reduction. you can set this value -15 to -1. if this value is small (-15),\n"
                   "The fractal will be rendered glitch-less but slow,\n"
                   "and is large (-1), It will be fast, but maybe shown visible glitches.");

        FnExplore::regenerateApprox(app, panel);
        panel.endCard();
    }

    void FnFractal::automaticIterations(RFF2 &app, SettingsPanel &panel) {
        panel.checkbox("Auto Iterations", &app.getSettings().fractal.perturbation.autoMaxIteration);
        panel.help("The maximum iteration is determined by the period of the reference.");
    }
    void FnFractal::absoluteIterationMode(RFF2 &app, SettingsPanel &panel) {
        panel.checkbox("Absolute Iteration Mode", &app.getSettings().fractal.perturbation.absoluteIterationMode);
    }
    void FnFractal::hnre(RFF2 &app, SettingsPanel &panel) {
        const bool captured = app.getSettings().fractal.hnre.hnrePeriodRequests.levels() > 0;
        if (!panel.beginCard("HNRE", [captured] { return captured; }))
            return;
        auto &hnre = app.getSettings().fractal.hnre;
        auto &hnreRequests = hnre.hnrePeriodRequests;
        const auto data = app.getCurrentRenderData();
        const auto *ref = data ? data->getReference() : nullptr;
        bool addCheck = ref && ref->hnreHighestData().logW4Norm < Constants::Fractal::HNRE_MAX_W4_LOG_RADIUS &&
                        ref->hnreHighestPeriodMultiplier() >= dex(Constants::Fractal::HNRE_MIN_PERIOD_MULTIPLIER) &&
                        ref->hnreCount() == hnreRequests.levels() + 1 && !hnre.lockLocationForHNRELoop;
        if (!addCheck) {
            ImGui::BeginDisabled();
        }

        if (panel.button("Capture Period", ImVec2(-FLT_MIN, 0))) {
            hnreRequests.append(ref->periodMat.getLevelPeriod(ref->periodMat.levels() - 1));
            app.getRequests().requestRecompute();
        }
        if (!addCheck) {
            ImGui::EndDisabled();
        }

        const bool removeCheck = ref && !hnre.lockLocationForHNRELoop &&
                                 (ref->hnreCount() < hnreRequests.levels() + 1 ||
                                  (ref->hnreHighestPeriodMultiplier() == dex::ONE && ref->hnreCount() > 1));
        if (!removeCheck) {
            ImGui::BeginDisabled();
        }
        if (panel.button("Remove Unused Captures", ImVec2(-FLT_MIN, 0))) {
            bool &reuse = app.getSettings().fractal.reference.reuse;
            if (!reuse) { // the reused reference is not generated by the current requests
                if (ref->hnreHighestPeriodMultiplier() == dex::ONE && ref->hnreCount() > 1) {
                    hnreRequests.removeLast();
                }
                while (ref->hnreCount() < hnreRequests.levels() + 1) {
                    hnreRequests.removeLast();
                }
            }
            reuse = false;
            app.getRequests().requestRecompute();
        }
        if (!removeCheck) {
            ImGui::EndDisabled();
        }
        panel.help("Hierarchical Nested Reference Estimation:\n"
                   "This feature allows you to quickly perform recursive zooming on a captured period.\n "
                   "There must be no nearby Minibrots larger than the captured Minibrot. \n"
                   "Additionally, the zoom location must be within the Minibrot area corresponding to the "
                   "captured period.\n"
                   "If you continue zooming outside this area, the image will appear distorted.");


        const bool lockCheck = hnre.lockLocationForHNRELoop || app.isLoopAvailable(app.getSettings().fractal);
        ImGui::BeginDisabled(!lockCheck);
        if (panel.checkbox("Endless Loop", &hnre.lockLocationForHNRELoop)) {
            if (!hnre.lockLocationForHNRELoop && ref) {
                // the location exists only in the first loop
                double &logZoom = app.getSettings().fractal.general.logZoom;
                logZoom = std::fmod(logZoom, data->calcLogZoomPerLoop());
            }
            app.getRequests().requestRecompute();
        }
        ImGui::EndDisabled();
        panel.help("The last captured period is connected to the first one, so you can zoom in endlessly.\n"
                   "The same image appears repeatedly, but it is rotated.\n"
                   "The location cannot be changed or saved until it is turned off.\n"
                   "It is available only if all captured periods are used at the current zoom,\n"
                   "the last one is located at the nucleus (use \"Locate Minibrot\" before capturing),\n"
                   "and the level never goes down while generating the reference.");

        panel.inputScalar("Radius Threshold", ImGuiDataType_U8, &hnre.hnreRadiusThresholdPower);
        panel.help("The exponent for the distance between z and the origin that is allowed for use at lower levels. \n"
                   "A smaller value results in faster processing but reduces image quality.\n"
                   "It is used only if the interference tolerance power is 0.");

        panel.inputScalar("Max Iteration Multiplier", ImGuiDataType_U16, &hnre.hnreMaxIterationMultiplier);
        panel.help("Max Iteration multiplier of each level period. if HNRE radius is too small, \n"
                   "The iterations has reached its maximum before escaping, \n"
                   "so the iteration cannot be displayed correctly.");

        ImGui::BeginDisabled(hnre.lockLocationForHNRELoop);
        if (panel.inputScalar("Interference Tolerance", ImGuiDataType_U8, &hnre.hnreInterferenceTolerancePower)) {
            app.getRequests().requestRecompute();
        }
        ImGui::EndDisabled();
        panel.help("The level goes down when the relative error of z can exceed 10^-n.\n"
                   "A larger value is more accurate, but it takes more time.\n"
                   "If the value is 0, the level never goes down while generating a reference,\n"
                   "so all of the periods must be a multiple of the captured period.\n"
                   "The location found with another value may be inaccurate.");


        const int end = std::min(Constants::UI::LIST_ELEMENTS_PER_PAGE, static_cast<int>(hnreRequests.levels()));


        const std::vector<dex> mergedPeriods = hnreRequests.mergedPeriodArray();
        for (int i = 0; i < (panel.isSearching() ? 0 : end); ++i) {
            if ((i & 3) != 0)
                ImGui::SameLine();
            std::string formatThousand = Utilities::numToString(rff_math::try_normalized_value(mergedPeriods[i]));
            ImGui::BeginDisabled();
            ImGui::Button(formatThousand.data());
            ImGui::EndDisabled();
        }

        panel.endCard();
    }


    void FnFractal::location(RFF2 &app, SettingsPanel &panel) {

        auto &frt = app.getSettings().fractal;

        static bool mpfInit = false;
        static mpf_t t;
        if (!mpfInit) {
            mpf_init(t);
            mpfInit = true;
        }

        static std::string real = frt.reference.center.real.to_string();
        static std::string imag = frt.reference.center.imag.to_string();
        static double logZoom = frt.general.logZoom;
        static std::string realCache = real;
        static std::string imagCache = imag;
        static double logZoomCache = logZoom;
        static bool locationChanged = false;
        static uint64_t loadedCount = 0;

        // follows the current location, unless the user is editing it
        const uint64_t count = app.getRequests().recomputeRequestCount;
        if (!locationChanged && !ImGui::IsAnyItemActive() && loadedCount != count + 1 &&
            app.getRequests().recomputeRequestedState == ComputeState::IDLE) {
            loadedCount = count + 1; // 0 is the initial state
            realCache = real = frt.reference.center.real.to_string();
            imagCache = imag = frt.reference.center.imag.to_string();
            logZoomCache = logZoom = frt.general.logZoom;
        }

        if (!panel.beginCard("Coordinate"))
            return;

        const bool locked = frt.hnre.lockLocationForHNRELoop;
        ImGui::BeginDisabled(locked);
        panel.inputText("Real", &realCache);
        if (ImGui::IsItemDeactivatedAfterEdit()) {


            if (mpf_set_str(t, realCache.data(), 10) == 0) {
                mpf_abs(t, t);
                if (mpf_cmp_d(t, Constants::Fractal::MAX_LOC_LEN) < 0) {
                    real = realCache;
                    locationChanged = true;
                } else {
                    realCache = real;
                }
            } else {
                realCache = real;
            }
        }
        panel.help("Sets the real part of center.");

        panel.inputText("Imag", &imagCache);
        if (ImGui::IsItemDeactivatedAfterEdit()) {

            if (mpf_set_str(t, imagCache.data(), 10) == 0) {
                mpf_abs(t, t);
                if (mpf_cmp_d(t, Constants::Fractal::MAX_LOC_LEN) < 0) {
                    imag = imagCache;
                    locationChanged = true;
                } else {
                    imagCache = imag;
                }
            } else {
                imagCache = imag;
            }
        }
        ImGui::EndDisabled();
        panel.help("Sets the imaginary part of center.");

        if (const auto data = app.getCurrentRenderData(); data && data->getReference()->hnreCount() > 1) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 0.5, 0.5, 1));
            panel.text("%s", "[!] HNRE has been activated. The location may be inaccurate!");
            ImGui::PopStyleColor();
        }


        if (panel.inputDouble("Log Zoom", &logZoomCache)) {
            logZoom = std::max(logZoomCache, Constants::Fractal::ZOOM_MIN);
            locationChanged = true;
        }
        panel.help("Sets the log scale of zoom.");

        const float half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) / 2;
        if (panel.button("Discard Changes", ImVec2(half, 0))) {
            real = frt.reference.center.real.to_string();
            imag = frt.reference.center.imag.to_string();
            logZoom = frt.general.logZoom;
            realCache = real;
            imagCache = imag;
            logZoomCache = logZoom;
            locationChanged = false;
        }
        if (!panel.isSearching())
            ImGui::SameLine();
        ImGui::BeginDisabled(!locationChanged);
        const bool applied = panel.button("Apply Location Changes", ImVec2(-FLT_MIN, 0), true);
        ImGui::EndDisabled();
        if (applied) {
            if (locationChanged) {
                if (!locked && !frt.hnre.lockLocationForHNRELoop) {
                    const int64_t exp10 = Perturbator::getExp10WithSettings(frt.reference, logZoom);
                    frt.reference.center = fixed_point_complex(real, imag, exp10);
                }
                frt.general.logZoom = logZoom;
                app.getRequests().requestRecompute();
                locationChanged = false;
            }
        }
        panel.endCard();
    }
} // namespace merutilm::rff2
