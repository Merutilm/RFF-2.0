//
// Created by Merutilm on 2025-05-04.
//

#pragma once
#include <cmath>

#include "../algorithm/PeriodMat.hpp"
#include "../constants/FractalConstants.hpp"

namespace merutilm::rff2::FrtDecimalizeIterationMethodUtil {


    inline void getModularPeriods(std::vector<double> &result, const PeriodMat &periodMat, const double paletteLength) {
        assert(paletteLength > 0);
        result.clear();
        for (size_t i = 0; i < periodMat.levels(); ++i) {
            auto periodPolynomial = periodMat.getLevelPeriod(i);
            double sum(periodPolynomial[0]);
            for (size_t j = 0; j < i; ++j) {
                sum += result[j] * periodPolynomial[j + 1];
            }
            result.push_back(std::fmod(sum, paletteLength));
        }
    }

    [[nodiscard]] inline double getPaletteOffsetFromIteration(const std::vector<double> &pmod, const std::span<const itt::ptb> iteration, const double iterationD, const double paletteLength) {
        assert(pmod.size() + 1 == iteration.size());
        double a = iteration[0];
        for (size_t i = 0; i < pmod.size(); ++i) {
            a += iteration[i + 1] * pmod[i];
        }
        return std::fmod(a + iterationD, paletteLength);
    }

    inline double getExteriorDoubleValueIterationRatio(const double prevIterDistance, const double currIterDistance,
                                                       const double bailout) {
        // prevIterDistance = p
        // currIterDistance = c
        // bailout = b
        //
        // a = b - p (p < b)
        // b = c - b (c > b)
        // 0 dec 1 decimal value
        // a : b ratio
        // ratio = a / (a + b) = (b - p) / (c - p)

        if (prevIterDistance == currIterDistance) {
            return 0.0;
        }
        return bailout >= Constants::Fractal::BAILOUT_THRESHOLD_ITERATION_SMOOTHING_METHOD
                       ? 1 - log(log(currIterDistance) / std::numbers::ln2) / std::numbers::ln2
                       : log1p(bailout * (bailout - prevIterDistance) / (currIterDistance - prevIterDistance)) /
                                 log1p(bailout);
    }
} // namespace merutilm::rff2::FrtDecimalizeIterationMethodUtil
