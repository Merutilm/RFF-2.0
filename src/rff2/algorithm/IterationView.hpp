//
// Created by Merutilm on 12/17/26.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <span>

#include "../calc/iteration_types.hpp"
namespace merutilm::rff2 {
    struct IterationView {
        std::span<itt::ptb> iterationsArray;
        double *logIteration;
        double *decIteration;
        double *paletteMod;
        double *stripe1Mod;
        double *stripe2Mod;
    };
}