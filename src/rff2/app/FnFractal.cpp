//
// Created by Merutilm on 2025-05-14.
//

#include "FnFractal.hpp"

#include "../algorithm/Perturbator.h"
#include "../util/ImGuiUtils.hpp"
#include "FnExplore.hpp"
#include "RFF2.hpp"
#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"

namespace merutilm::rff2 {

    void FnFractal::reference(RFF2 &app) {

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

        ImGuiUtils::BeginSettings("Reference");

        ImGui::InputText("Real", &realCache);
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
        ImGuiUtils::HelpMarker("Sets the real part of center.");

        ImGui::InputText("Imag", &imagCache);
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
        ImGuiUtils::HelpMarker("Sets the imaginary part of center.");


        if (ImGui::InputDouble("Log Zoom", &logZoomCache)) {
            logZoom = std::max(logZoomCache, Constants::Fractal::ZOOM_MIN);
            locationChanged = true;
        }
        ImGuiUtils::HelpMarker("Sets the log scale of zoom.");

        if (ImGui::Button("Load Current Location", ImVec2(-FLT_MIN, 0))) {
            real = frt.reference.center.real.to_string();
            imag = frt.reference.center.imag.to_string();
            logZoom = frt.general.logZoom;
            realCache = real;
            imagCache = imag;
            logZoomCache = logZoom;
            locationChanged = false;
        }
        if (ImGui::Button("Apply Location Changes", ImVec2(-FLT_MIN, 0))) {
            const int64_t exp10 = Perturbator::getExp10WithSettings(frt.reference, logZoom);
            if (locationChanged) {
                frt.reference.center = fixed_point_complex(real, imag, exp10);
                frt.general.logZoom = logZoom;
                app.getRequests().requestRecompute();
                locationChanged = false;
            }
        }
        ImGui::Checkbox("Reuse Reference", &frt.reference.reuse);
        ImGuiUtils::HelpMarker("Sets the reuse reference method.");

        ImGui::Checkbox("Use Fixed Precision", &frt.reference.useFixedPrecision);
        if (frt.reference.useFixedPrecision &&
            ImGui::InputScalar("Fixed Precision", ImGuiDataType_S64, &frt.reference.fixedPrecisionNeg)) {
            frt.reference.fixedPrecisionNeg = std::max(static_cast<int64_t>(1), frt.reference.fixedPrecisionNeg);
        }
        if (ImGui::InputScalar("Reference Partition Size", ImGuiDataType_U32, &frt.reference.partitionSize)) {
            frt.reference.partitionSize = std::max(frt.reference.partitionSize, static_cast<uint32_t>(128));
        }
        ImGuiUtils::HelpMarker("the interval between checkpoints, stored with arbitrary precision, used to find a "
                               "nucleus that matches the current period.");
        ImGui::InputScalar("Minimum Reference Compressor Unit's Size", ImGuiDataType_U32,
                           &frt.reference.compression.minCompressSize);
        ImGuiUtils::HelpMarker(
                "When compressing references, sets the minimum amount of references to compress at one time.\n"
                "Reference compression slows down the calculation but frees up memory space.\n"
                "If enabled, Generating MP-Approximation Table also use compression and acceleration if possible.\n"
                "Depending on the reference orbit, memory usage may the same or decrease compared to when it is "
                "unused.\n"
                "set 0 to disable.");


        ImGui::InputScalar("Reference Compression Threshold", ImGuiDataType_U8,
                           &frt.reference.compression.compressionThresholdPower);
        ImGuiUtils::HelpMarker(
                "When compressing references, sets the negative exponents of ten of minimum error to be considered "
                "equal.\n"
                "Reference compression slows down the calculation but frees up memory space.\n"
                "If enabled, Generating MP-Approximation Table also use compression and acceleration if possible.\n"
                "Depending on the reference orbit, memory usage may the same or decrease compared to when it is "
                "unused.\n"
                "set 0 to disable.");

        if (ImGui::InputScalar("Reference Synchronization Interval", ImGuiDataType_U32,
                               &frt.reference.sync.referenceSynchronizationInterval)) {
            frt.reference.sync.referenceSynchronizationInterval =
                    std::max(frt.reference.sync.referenceSynchronizationInterval, 1u);
        }
        ImGuiUtils::HelpMarker(
                "Sets the synchronization interval between the reference array\n"
                "and arbitrary-precision operation when calculating references. When the value is small,\n"
                "it guarantees high quality but is slow because the synchronization happens every iterations.\n"
                "when the value is high, resulting lower quality but is faster. single-precision reference "
                "synchronization interval is divided by 4.  set 1 to fully sync.");

        ImGui::InputScalar("Reference Synchronization Radius", ImGuiDataType_U8,
                           &frt.reference.sync.referenceSynchronizationRadiusPower);
        ImGuiUtils::HelpMarker(
                "If only the Reference Synchronization Interval is set,\n"
                "when the periodic point is reached and it is not a multiple of its value,\n"
                "the calculation will be resulted so weird due to significant mismatch with\n"
                "arbitrary-precision operations caused by precision loss. This setting determines within the "
                "radius : \n"
                "10^(-value) from the origin to be considered the periodic point.\n"
                "set 0 to fully sync.");

        ImGui::Checkbox("Parallel reference calculation", &frt.reference.useParallelRefCalculation);
        ImGuiUtils::HelpMarker("Sets whether or not the reference calculation should be parallel.\n"
                               "It is effective for deep-zoom.");
        ImGuiUtils::EndSettings();
    }
    void FnFractal::iterations(RFF2 &app) {

        ImGuiUtils::BeginSettings("Iterations");

        auto &calc = app.getSettings().fractal;
        static std::string maxIterStr;
        maxIterStr = itt::u128tostr(calc.perturb.maxIteration);
        if (ImGui::InputText("Max Iteration", &maxIterStr)) {
            calc.perturb.maxIteration = itt::strtou128(maxIterStr);
        }


        ImGuiUtils::HelpMarker("Set maximum iteration. It is disabled when Auto iteration is enabled.");


        ImGui::InputScalar("Auto Iteration Multiplier", ImGuiDataType_U16, &calc.perturb.autoIterationMultiplier);
        ImGuiUtils::HelpMarker("Set auto iteration multiplier. It is disabled when Auto iteration is disabled.");

        if (ImGui::InputFloat("Bailout", &calc.general.bailout)) {
            calc.general.bailout = std::clamp(calc.general.bailout, 2.001f, 32767.f);
        }
        ImGuiUtils::HelpMarker("Sets The Bailout radius");


        ImGui::InputScalar("Interior Detection Threshold", ImGuiDataType_U8, &calc.perturb.interiorDetectRadiusPower);
        ImGuiUtils::HelpMarker("Set the interior detection threshold. It calculates the distance between the "
                               "previous and current z at the periodic point.\n"
                               "if the distance is smaller than \"10^-value\", this pixel is set to interior and "
                               "all subsequent iterations are skipped. Set 0 to disable it.");

        ImGui::Checkbox("Smooth Iteration", &calc.perturb.smoothIteration);
        ImGuiUtils::HelpMarker("Sets smooth iterations.");
        ImGuiUtils::EndSettings();
    }

    void FnFractal::mpa(RFF2 &app) {

        ImGuiUtils::BeginSettings("MP-Approximation");
        auto &[minSkipReference, maxMultiplierBetweenLevel, epsilonPower] = app.getSettings().fractal.mpa;

        if (ImGui::InputScalar("Min Skip Reference", ImGuiDataType_U16, &minSkipReference)) {
            minSkipReference = std::max(minSkipReference, static_cast<uint16_t>(4));
        }
        ImGuiUtils::HelpMarker("Set minimum skipping reference iteration when creating a table.");

        if (ImGui::InputScalar("Max Multiplier Between Level", ImGuiDataType_U8, &maxMultiplierBetweenLevel)) {
            maxMultiplierBetweenLevel = std::max(maxMultiplierBetweenLevel, static_cast<uint8_t>(2));
        }
        ImGuiUtils::HelpMarker(
                "Set maximum multiplier between adjacent skipping levels.\n"
                "This means the maximum multiplier of two adjacent periods for the new period that inserts between "
                "them,\n"
                "So the multiplier between the two periods may in the worst case be the square of this.");

        if (ImGui::InputFloat("Precision Level", &epsilonPower)) {
            epsilonPower = std::clamp(epsilonPower, -15.f, -1.f);
        }
        ImGuiUtils::HelpMarker(
                "Set the precision level based on powers of ten (epsilon).\n"
                "Useful for glitch reduction. you can set this value -15 to -1. if this value is small (-15),\n"
                "The fractal will be rendered glitch-less but slow,\n"
                "and is large (-1), It will be fast, but maybe shown visible glitches.");

        FnExplore::regenerateApprox(app);
        ImGuiUtils::EndSettings();
    }

    void FnFractal::automaticIterations(RFF2 &app) {
        ImGui::Checkbox("Auto Iterations", &app.getSettings().fractal.perturb.autoMaxIteration);
    }
    void FnFractal::absoluteIterationMode(RFF2 &app) {
        ImGui::Checkbox("Absolute Iteration Mode", &app.getSettings().fractal.perturb.absoluteIterationMode);
    }
    void FnFractal::hnre(RFF2 &app) {
        ImGuiUtils::BeginSettings("HNRE (Experimental)");
        auto &hnreRequests = app.getSettings().fractal.reference.hnrePeriodRequests;
        auto &ptb = app.getSettings().fractal.perturb;
        auto *ref = app.getCurrentRenderData() ? app.getCurrentRenderData()->getReference() : nullptr;
        itt::ref lastPeriod = ref ? ref->hnreHighestData().longestPeriod() : 1;

        bool addCheck = (lastPeriod > Constants::Fractal::HNRE_MIN_PERIOD);
        if (!addCheck) {
            ImGui::BeginDisabled();
        }

        if (ImGui::Button("Capture Period", ImVec2(-FLT_MIN, 0))) {
            hnreRequests.emplace_back(lastPeriod);
            app.getRequests().requestRecompute();
        }
        if (!addCheck) {
            ImGui::EndDisabled();
        }

        // ImGui::SameLine();"
        const bool removeCheck = ref && ref->hnreCount() < hnreRequests.size() + 1;
        if (!removeCheck) {
            ImGui::BeginDisabled();
        }
        if (ImGui::Button("Remove Unused Captures", ImVec2(-FLT_MIN, 0))) {
            while (ref->hnreCount() < hnreRequests.size() + 1) {
                hnreRequests.pop_back();
            }
        }
        if (!removeCheck) {
            ImGui::EndDisabled();
        }
        ImGuiUtils::HelpMarker("Hierarchical Nested Reference Estimation:\n"
                               "This feature allows you to quickly perform recursive zooming on a captured period.\n "
                               "There must be no nearby Minibrots larger than the captured Minibrot. \n"
                               "Additionally, the zoom location must be within the Minibrot area corresponding to the "
                               "captured period.\n"
                               "If you continue zooming outside this area, the image will appear distorted.");


        ImGui::InputScalar("HNRE Radius Threshold Power", ImGuiDataType_U8, &ptb.hnreRadiusThresholdPower);
        ImGuiUtils::HelpMarker(
                "The exponent for the distance between z and the origin that is allowed for use at lower levels. \n"
                "A smaller value results in faster processing but reduces image quality.");

        ImGui::InputScalar("HNRE Max Iteration Multiplier", ImGuiDataType_U16, &ptb.hnreMaxIterationMultiplier);
        ImGuiUtils::HelpMarker("Max Iteration multiplier of each level period. if HNRE radius is too small, \n"
                               "The iterations has reached its maximum before escaping, \n"
                               "so the iteration cannot be displayed correctly.");

        ImGuiUtils::BeginSmoothScrollableChild("##TxtList", ImVec2(-FLT_MIN, Constants::UI::LIST_HEIGHT));

        const int end = std::min(Constants::UI::LIST_ELEMENTS_PER_PAGE, static_cast<int>(hnreRequests.size()));

        if (ImGui::BeginTable("##TxtTable", 4)) {
            itt::ref p = 1;
            for (int i = 0; i < end; ++i) {
                ImGui::TableNextColumn();
                ImGui::PushID(i);
                std::string formatThousand = Utilities::numToString(p *= hnreRequests[i]);
                ImGui::Text("%s", formatThousand.data());
                ImGui::SameLine();

                ImGui::PopID();
            }
            ImGui::EndTable();
        }

        ImGui::EndChild();
        ImGuiUtils::EndSettings();
    }


} // namespace merutilm::rff2
