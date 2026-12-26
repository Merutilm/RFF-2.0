//
// Created by Merutilm on 2025-05-04.
// Modified by Claude Opus 5.6 on 2026-12-22.
//

#pragma once
#include <cmath>
#include <gmp.h>

#include "../algorithm/HNREPeriodMat.hpp"
#include "../constants/FractalConstants.hpp"

namespace merutilm::rff2::FrtDecimalizeIterationMethodUtil {

    /** The remainder of the product of the omitted periods. It is exact because paletteLength is (integer) * 2^exponent. */
    [[nodiscard]] inline double getModularUnit(const HNREOmittedPeriods &omittedPeriods, const double paletteLength) {
        if (omittedPeriods.levels == 0)
            return 1;

        constexpr int MANTISSA_BITS = std::numeric_limits<double>::digits;
        int exponent;
        const double mantissa = std::ldexp(std::frexp(paletteLength, &exponent), MANTISSA_BITS);
        exponent -= MANTISSA_BITS;

        mpz_t remainder, modulus;
        mpz_init(remainder);
        mpz_init_set_d(modulus, mantissa);
        if (exponent > 0)
            mpz_mul_2exp(modulus, modulus, exponent);

        omittedPeriods.calcRemainder(remainder, modulus);
        if (exponent < 0) {
            mpz_mul_2exp(remainder, remainder, -exponent);
            mpz_mod(remainder, remainder, modulus);
        }

        const double result = std::ldexp(mpz_get_d(remainder), std::min(exponent, 0));
        mpz_clears(remainder, modulus, nullptr);
        return result;
    }

    /** @param result [i] is the remainder of a single iteration of level i, so the length is (levels + 1) */
    inline void getModularPeriods(std::vector<double> &result, const HNREPeriodMat &periodMat, const double paletteLength) {
        assert(paletteLength > 0);
        result.clear();

        result.push_back(getModularUnit(periodMat.getOmittedPeriods(), paletteLength));

        for (size_t i = 0; i < periodMat.levels(); ++i) {
            auto periodPolynomial = periodMat.getLevelPeriod(i);
            double sum = 0;
            for (size_t j = 0; j <= i; ++j) {
                sum += result[j] * periodPolynomial[j];
            }
            result.push_back(std::fmod(sum, paletteLength));
        }
    }

    /**
     * pmod is the result of getModularPeriods(), iteration[i] is multiplied by pmod[i].
     * The period of the highest level is not used, unless iteration contains the multiplier of it.
     */
    [[nodiscard]] inline double getPaletteOffsetFromIteration(const std::vector<double> &pmod, const std::span<const itt::ptb> iteration, const double iterationD, const double paletteLength) {
        assert(!iteration.empty() && iteration.size() <= pmod.size());
        double a = 0;
        for (size_t i = 0; i < iteration.size(); ++i) {
            a += std::fmod(static_cast<double>(iteration[i]) * pmod[i], paletteLength);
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
