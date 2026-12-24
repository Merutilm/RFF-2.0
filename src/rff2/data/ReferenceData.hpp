//
// Created by Merutilm on 11/9/26.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include "../algorithm/HNREPeriodMat.hpp"
#include "../calc/iteration_types.hpp"
#include "../settings/FrtGeneralSettings.hpp"
#include "../settings/FrtReferenceSettings.hpp"
#include "HNREReferenceData.hpp"
#include "HNRERowData.hpp"
namespace merutilm::rff2 {

    template<Number Num>
    class HNREReferenceView;

    struct ReferenceDataBase {
        FrtGeneralSettings generalSettings;
        FrtReferenceSettings refSettings;
        fixed_point_complex c;
        dex dcMax;
        HNREPeriodMat periodMat;
        std::vector<HNRERowData> hnreRows;

        ReferenceDataBase() = default;

        explicit ReferenceDataBase(FrtGeneralSettings generalSettings, FrtReferenceSettings refSettings,
                                   fixed_point_complex &&c, dex dcMax, HNREPeriodMat &&periodMat,
                                   std::vector<HNRERowData> &&hnreRows) :
            generalSettings(std::move(generalSettings)), refSettings(std::move(refSettings)), c(std::move(c)),
        dcMax(dcMax), periodMat(std::move(periodMat)), hnreRows(std::move(hnreRows)) {}

        virtual ~ReferenceDataBase() = default;

        [[nodiscard]] virtual const HNREDataBase &segmentData(size_t index) const = 0;

        /** The number of segments. It is same as the number of rows if the level never goes down. */
        [[nodiscard]] virtual size_t segmentCount() const = 0;

        [[nodiscard]] virtual size_t calcTotalLength() const = 0;

        [[nodiscard]] dex hnreMergedPeriod() const { return hnreRows.back().mergedPeriod; }

        [[nodiscard]] const HNRERowData &hnreHighestData() const { return hnreRows.back(); }

        /** The ratio between the periods of the last two rows. */
        [[nodiscard]] dex hnreHighestPeriodMultiplier() const {
            const dex prevPeriod = hnreRows.size() == 1 ? dex::ONE : hnreRows[hnreRows.size() - 2].mergedPeriod;
            return rff_math::try_normalized_value(hnreRows.back().mergedPeriod / prevPeriod);
        }

        /**
         * The radius of the view in the coordinates of the last row.
         * @param viewDcMax maximum dc of the view, it can be different from the generated one if the reference is reused
         */
        [[nodiscard]] dex calcHighestDcMax(const dex viewDcMax) const {
            return rff_math::try_normalized_value(hnreRows.back().dcMaxAdjusted * (viewDcMax / dcMax));
        }

        /** The number of rows. */
        [[nodiscard]] size_t hnreCount() const { return hnreRows.size(); }

        /** log10 of the largest transform between the levels, 0 if there is only one level. */
        [[nodiscard]] double hnreMaxLogTransform() const {
            double result = 0;
            for (size_t i = 0; i + 1 < hnreRows.size(); ++i) {
                result = std::max({result, rff_math::log10(hnreRows[i].dcTransform.norm()),
                                   rff_math::log10(hnreRows[i].dzTransform.norm())});
            }
            return result;
        }

        [[nodiscard]] fixed_point_complex hnreApproximateNucleusOffset(const int64_t exp10) const {
            fixed_point_complex off = hnreRows.back().mbNucleusOff.create_variant(exp10);
            auto temps = fixed_point_util::create_temps(exp10);
            for (size_t i = 0; i < hnreRows.size() - 1; ++i) {
                const complex<dex> transform0 = hnreRows[i].dcTransform;
                fixed_point_complex transform(transform0.re, transform0.im, exp10);
                fixed_point_complex::div(off, off, transform, temps);
            }
            return off;
        }
    };

    template<Number Num>
    struct ReferenceData : ReferenceDataBase {
        /** Every segment in the processing order. */
        std::vector<HNREReferenceData<Num>> hnreList;

        explicit ReferenceData(FrtGeneralSettings generalSettings, FrtReferenceSettings refSettings,
                               fixed_point_complex &&c, dex dcMax, std::vector<HNREReferenceData<Num>> &&hnreList, HNREPeriodMat &&periodMat,
                               std::vector<HNRERowData> &&hnreRows) :
            ReferenceDataBase(std::move(generalSettings), std::move(refSettings), std::move(c), dcMax, std::move(periodMat),
                              std::move(hnreRows)),
            hnreList(std::move(hnreList)) {}

        [[nodiscard]] size_t calcTotalLength() const override {
            size_t length = 0;
            for (auto &hnreData: hnreList) {
                length += hnreData.getCompressedArray().size();
            }
            return length;
        }

        [[nodiscard]] const HNREDataBase &segmentData(const size_t index) const override { return hnreList[index]; }

        [[nodiscard]] size_t segmentCount() const override { return hnreList.size(); }
    };

} // namespace merutilm::rff2
