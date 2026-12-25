//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <algorithm>
#include <cstdint>

#include "../calc/exponent.hpp"

namespace merutilm::rff2 {

    /** The convergence of the locator. */
    struct LocateHistory {
        static constexpr uint32_t MAX_STAGNANT_STEPS = 10;

        int64_t dcExp10 = 10;
        int64_t newtonRadiusExp10 = INT64_MIN; // the number of digits is doubled by a step, if dc is smaller than it
        dex minError = dex::ZERO; // zero if there are no finished steps
        uint32_t stagnantSteps = 0; // the number of steps after minError is updated

        /** @return false if it does not converge */
        [[nodiscard]] bool update(const int64_t dcCurrExp10, const dex error) {
            const int64_t prevExp10 = dcExp10;
            dcExp10 = dcCurrExp10;
            // Newton's method : (new dc) = dc^2 / radius. The radius is underestimated if dc is limited by the precision.
            if (!minError.is_zero())
                newtonRadiusExp10 = std::max(newtonRadiusExp10, prevExp10 * 2 - dcCurrExp10);

            // The distance is not a proper criterion, because it is almost constant if the nucleus is too far.
            // The error decreases by 1/e at every step in that case, but it can be increased temporarily near the nucleus.
            if (minError.is_zero() || error * dex(2) < minError) {
                minError = error;
                stagnantSteps = 0;
            } else {
                ++stagnantSteps;
            }
            return stagnantSteps < MAX_STAGNANT_STEPS && dcCurrExp10 - prevExp10 <= 10;
        }

        /** The number of digits to be added to the half of the aim, divided by 4. */
        [[nodiscard]] int64_t calcExp10Decrement(const int64_t srcExp10) const {
            // The radius of Newton's method can be larger than the estimated value.
            const int64_t radiusExp10 = std::max(srcExp10, newtonRadiusExp10);
            return std::max({static_cast<int64_t>(1), srcExp10 - dcExp10, (srcExp10 + radiusExp10 * 3) / 4 - dcExp10});
        }

        /** The precision of the next step. The full precision is not required if it is far from the nucleus. */
        [[nodiscard]] int64_t calcStepExp10(const int64_t aimExp10) const {
            // magic number 4 is double-step behind newton precision.
            const int64_t srcExp10 = aimExp10 / 2;
            return std::max(srcExp10 - calcExp10Decrement(srcExp10) * 4, aimExp10);
        }
    };
} // namespace merutilm::rff2
