//
// Created by Merutilm on 2025-06-25.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once

#include <string>

#include "../algorithm/HNREPeriodMat.hpp"
#include "../calc/iteration_types.hpp"
#include "RFFBinary.hpp"

namespace merutilm::rff2 {

    struct RFFLocationBinary final : RFFBinary{
        double logZoom;
        std::string real;
        std::string imag;
        double logMaxIteration;
        HNREPeriodMat hnrePeriodRequests;
        uint8_t hnreInterferenceTolerancePower;

        static const RFFLocationBinary DEFAULT;

        explicit RFFLocationBinary(double logZoom, std::string real, std::string imag, double logMaxIteration,
                          HNREPeriodMat hnrePeriodRequests, uint8_t hnreInterferenceTolerancePower);
        [[nodiscard]] static RFFLocationBinary read(std::ifstream &in);

        void exportAsKeyframe(const std::filesystem::path &dir) const;

        void write(std::ofstream &out) const;
    };
}
