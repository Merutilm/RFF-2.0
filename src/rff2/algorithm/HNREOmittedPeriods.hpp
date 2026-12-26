//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <gmp.h>
#include <vector>
#include "../calc/iteration_types.hpp"
#include "../calc/rff_math.hpp"
namespace merutilm::rff2 {

    /**
     * The periods of the levels which are omitted by the HNRE loop. The number of them is proportional to the zoom, so
     * only a single loop is stored.
     */
    struct HNREOmittedPeriods {
        std::vector<itt::ref> loop; // the period of level i is loop[i % loop.size()]
        size_t levels = 0; // the number of the omitted levels

        friend bool operator==(const HNREOmittedPeriods &, const HNREOmittedPeriods &) = default;

        /** The product of all omitted periods. */
        [[nodiscard]] dex calcProduct() const {
            if (levels == 0)
                return dex::ONE;

            const auto multiply = [this](const size_t count) {
                dex result = dex::ONE;
                for (size_t i = 0; i < count; ++i) {
                    result = rff_math::try_normalized_value(result * dex(static_cast<double>(loop[i])));
                }
                return result;
            };
            return rff_math::try_normalized_value(rff_math::pow(multiply(loop.size()), levels / loop.size()) *
                                                  multiply(levels % loop.size()));
        }

        /**
         * The exact remainder of the product of all omitted periods.
         * @param result it must be initialized
         * @param modulus a positive integer
         */
        void calcRemainder(mpz_t result, const mpz_t modulus) const {
            mpz_t rest, period;
            mpz_inits(rest, period, nullptr);
            mpz_set_ui(result, 1);
            mpz_set_ui(rest, 1);

            for (size_t i = 0; i < loop.size(); ++i) {
                mpz_import(period, 1, -1, sizeof(itt::ref), 0, 0, &loop[i]);
                mpz_mul(result, result, period);
                mpz_mod(result, result, modulus);
                if (i + 1 == levels % loop.size())
                    mpz_set(rest, result);
            }

            if (!loop.empty()) {
                const uint64_t loops = levels / loop.size();
                mpz_import(period, 1, -1, sizeof(uint64_t), 0, 0, &loops);
                mpz_powm(result, result, period, modulus);
            }

            mpz_mul(result, result, rest);
            mpz_mod(result, result, modulus);
            mpz_clears(rest, period, nullptr);
        }
    };
} // namespace merutilm::rff2
