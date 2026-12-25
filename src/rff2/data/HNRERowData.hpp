//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#pragma once

#include "../algorithm/ReferenceUtils.hpp"
#include "../calc/fixed_point_complex.hpp"

namespace merutilm::rff2 {

    /**
     * The information of a row of the period matrix.
     * Row n starts from the origin of level n, and it defines the transform from level n to level n+1.
     * One step of level n+1 is same as the entire period of row n.
     */
    struct HNRERowData {
        fixed_point_complex inputC{};
        fixed_point_complex mbNucleus{};
        fixed_point_complex mbNucleusOff{};
        fixed_point_complex nextCInput{};
        fixed_point_complex fzgAn{};

        complex<dex> dcTransform;
        complex<dex> dzTransform;

        double logW4Norm = 0;
        dex dcMaxAdjusted;
        dex mergedPeriod;

        /** A step of level n+1 is not interfered if |z|^2 * interferenceRatio is small enough. */
        dex interferenceRatio;
        /** maximum value of |A| / |z|^2 in this row, in the coordinate of the upper level. Same as interferenceRatio. */
        dex fpgAnRatio;
        /** maximum value of (dz radius) / |z|^2 in this row. */
        dex fpgRatio;

        // segments of ReferenceData::hnreList
        size_t firstSegment = 0;
        size_t segmentCount = 0;

        HNRERowData() = default;

        explicit HNRERowData(fixed_point_complex &z, fixed_point_complex &c, fixed_point_complex &fzgAnArb,
                             const complex<dex> &fpgBn, const double logW4Norm,
                             const dex dcMaxAdjusted, const dex mergedPeriod, const dex maxAnDivZ, const dex maxAnDivZ2,
                             const dex fpgRatio, const size_t firstSegment, const size_t segmentCount,
                             const int64_t exp10, std::array<fixed_point_decimal, fixed_point_util::TEMPS_COUNT> &temps) :
            inputC(c), logW4Norm(logW4Norm), dcMaxAdjusted(dcMaxAdjusted),
            mergedPeriod(mergedPeriod), fpgRatio(fpgRatio), firstSegment(firstSegment), segmentCount(segmentCount) {
            mbNucleusOff.set_exp10(exp10);
            mbNucleus.set_exp10(exp10);
            nextCInput.set_exp10(exp10);

            fzgAnArb.set_exp10(exp10);
            z.set_exp10(exp10);
            c.set_exp10(exp10);

            for (auto &temp: temps) {
                temp.set_exp10(exp10, false);
            }

            const auto fzgAn0 = static_cast<complex<dex>>(fzgAnArb);

            dcTransform = complex<dex>::safe_wrap(fzgAn0 * fpgBn);
            dzTransform = complex<dex>::safe_wrap(fzgAn0);
            interferenceRatio = rff_math::try_normalized_value(maxAnDivZ / dzTransform.norm_sqr_dex());
            fpgAnRatio = rff_math::try_normalized_value(maxAnDivZ2 / dzTransform.norm_sqr_dex());

            ReferenceUtils::calcCenterOffset(mbNucleusOff, z, fixed_point_complex(fpgBn.re, fpgBn.im, exp10), temps);

            fixed_point_complex::mul(nextCInput, fzgAnArb, z, temps);
            fixed_point_complex::add(mbNucleus, c, mbNucleusOff);
            fzgAn = fzgAnArb;
        }

        /** The amplitude of dc, B = (dcTransform / dzTransform). */
        [[nodiscard]] complex<dex> fpgBn() const { return (dcTransform / dzTransform).try_normalized_value(); }

        /**
         * The upper bound of (dz radius) / |z|^2 while a single step of the upper level is processed.
         * @param z z of the upper level
         * @param fpgBn dz/dc of the upper level
         * @param dcMax maximum dc of the upper level
         */
        [[nodiscard]] dex fpgSkipRatio(const complex<dex> &z, const complex<dex> &fpgBn, const dex dcMax) const {
            return rff_math::try_normalized_value(dex(2) * z.norm() * fpgBn.norm() * fpgAnRatio * dcMax + fpgRatio);
        }
    };
} // namespace merutilm::rff2
