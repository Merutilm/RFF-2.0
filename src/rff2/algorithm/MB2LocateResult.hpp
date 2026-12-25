//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include "../calc/fixed_point_complex.hpp"

namespace merutilm::rff2 {

    struct MB2LocateResult {
        static constexpr double LOG_ZOOM_OFFSET = 2; // from the size of the Minibrot

        fixed_point_complex center;
        double logZoom{};
    };
} // namespace merutilm::rff2
