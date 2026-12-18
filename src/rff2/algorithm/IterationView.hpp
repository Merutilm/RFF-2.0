//
// Created by Merutilm on 12/17/26.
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
        double *slopeMod;
    };
}