#pragma once

#include "FrtGeneralSettings.hpp"
#include "FrtHNRESettings.hpp"
#include "FrtMPASettings.h"
#include "FrtPerturbationSettings.hpp"
#include "FrtReferenceSettings.hpp"

namespace merutilm::rff2 {
    struct FractalSettings final {
        FrtGeneralSettings general;
        FrtReferenceSettings reference;
        FrtMPASettings mpa;
        FrtPerturbationSettings perturbation;
        FrtHNRESettings hnre;
    };
}
