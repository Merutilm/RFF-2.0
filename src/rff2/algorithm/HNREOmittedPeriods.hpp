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
        /** The rows of the period matrix, the row of level i is loop[i % loop.size()]. */
        std::vector<std::vector<itt::ref>> loop;
        size_t levels = 0; // the number of the omitted levels

        friend bool operator==(const HNREOmittedPeriods &, const HNREOmittedPeriods &) = default;

        /** The entire period of the highest omitted level. */
        [[nodiscard]] dex calcPeriod() const {
            if (levels == 0)
                return dex::ONE;

            std::vector<dex> periods; // [i] = the entire period of the first i rows
            periods.push_back(dex::ONE);
            for (const std::vector<itt::ref> &row: loop) {
                dex period = dex::ZERO;
                for (size_t i = 0; i < row.size(); ++i) {
                    period += periods[i] * dex(static_cast<double>(row[i]));
                }
                periods.push_back(rff_math::try_normalized_value(period));
            }

            return rff_math::try_normalized_value(rff_math::pow(periods.back(), levels / loop.size()) *
                                                  periods[levels % loop.size()]);
        }

        /**
         * The exact remainder of calcPeriod().
         * @param result it must be initialized
         * @param modulus a positive integer
         */
        void calcRemainder(mpz_t result, const mpz_t modulus) const {
            mpz_set_ui(result, 1);
            if (loop.empty())
                return;

            std::vector<__mpz_struct> periods(loop.size() + 1); // same as calcPeriod()
            for (__mpz_struct &period: periods) {
                mpz_init(&period);
            }

            mpz_t count;
            mpz_init(count);
            mpz_set_ui(&periods[0], 1);
            for (size_t r = 0; r < loop.size(); ++r) {
                __mpz_struct *period = &periods[r + 1];
                for (size_t i = 0; i < loop[r].size(); ++i) {
                    mpz_import(count, 1, -1, sizeof(itt::ref), 0, 0, &loop[r][i]);
                    mpz_addmul(period, &periods[i], count);
                }
                mpz_mod(period, period, modulus);
            }

            const uint64_t loops = levels / loop.size();
            mpz_import(count, 1, -1, sizeof(uint64_t), 0, 0, &loops);
            mpz_powm(result, &periods.back(), count, modulus);
            mpz_mul(result, result, &periods[levels % loop.size()]);
            mpz_mod(result, result, modulus);

            mpz_clear(count);
            for (__mpz_struct &period: periods) {
                mpz_clear(&period);
            }
        }
    };
} // namespace merutilm::rff2
