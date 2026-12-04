//
// Created by Merutilm on 12/4/26.
//

#pragma once
#include <vector>
#include "../calc/iteration_types.hpp"
namespace merutilm::rff2 {
    struct FrtHNRESettings {
        std::vector<itt::ref> hnrePeriodRequests;
        uint8_t hnreRadiusThresholdPower;
        uint16_t hnreMaxIterationMultiplier;
    };

}