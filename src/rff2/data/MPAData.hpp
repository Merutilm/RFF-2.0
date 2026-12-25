//
// Created by Merutilm on 11/15/26.
// Modified by Claude Opus 5.6 on 2026-12-26.
//
#pragma once
#include "../settings/FrtMPASettings.h"
#include "../calc/templates.hpp"
#include "HNREMPAData.hpp"
namespace merutilm::rff2 {


    template<Number Num>
    struct MPAData {
        // settings
        FrtMPASettings mpaSettings{};

        // important data to generate, one for each chain. In the HNRE loop, they are adjusted to the size of the minibrot
        std::vector<HNREMPAData<Num>> originalHNREList;

        // Adjusted to the current view, empty if it is not the HNRE loop.
        // Same indices as the original, but only the chain of the highest level is generated.
        std::vector<HNREMPAData<Num>> loopedHNREList;
    };
} // namespace merutilm::rff2
