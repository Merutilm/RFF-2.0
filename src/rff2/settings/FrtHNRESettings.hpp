//
// Created by Merutilm on 12/4/26.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include "../algorithm/HNREPeriodMat.hpp"
namespace merutilm::rff2 {
    struct FrtHNRESettings {
        HNREPeriodMat hnrePeriodRequests;
        uint8_t hnreRadiusThresholdPower;
        uint16_t hnreMaxIterationMultiplier;
        /** The tolerance is 10^-n. 0 : disabled, the level never goes down. (HNRE-Special) */
        uint8_t hnreInterferenceTolerancePower;
        /** The last captured row is connected to the first one, and only the zoom can be changed. */
        bool lockLocationForHNRELoop = false;
    };

}