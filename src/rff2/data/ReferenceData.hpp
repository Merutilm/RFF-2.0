//
// Created by Merutilm on 11/9/26.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include "../algorithm/HNREPeriodMat.hpp"
#include "../calc/iteration_types.hpp"
#include "../settings/FrtGeneralSettings.hpp"
#include "../settings/FrtReferenceSettings.hpp"
#include "HNREReferenceChain.hpp"
namespace merutilm::rff2 {

    template<Number Num>
    class HNREReferenceView;

    struct ReferenceDataBase {
        FrtGeneralSettings generalSettings;
        FrtReferenceSettings refSettings;
        fixed_point_complex c;
        dex dcMax;
        HNREPeriodMat periodMat;
        /** The index of the chain which starts each level, same as the first chain of each references. */
        std::vector<size_t> levelRowStartChainIndices;

        ReferenceDataBase() = default;

        explicit ReferenceDataBase(FrtGeneralSettings generalSettings, FrtReferenceSettings refSettings,
                                   fixed_point_complex &&c, dex dcMax, HNREPeriodMat &&periodMat,
                                   std::vector<size_t> &&levelChains) :
            generalSettings(std::move(generalSettings)), refSettings(std::move(refSettings)), c(std::move(c)),
        dcMax(dcMax), periodMat(std::move(periodMat)), levelRowStartChainIndices(std::move(levelChains)) {}

        virtual ~ReferenceDataBase() = default;

        [[nodiscard]] virtual const HNREDataBase &chainData(size_t index) const = 0;

        /** The number of chains. It is same as the number of rows if the level never goes down. */
        [[nodiscard]] virtual size_t chainCount() const = 0;

        [[nodiscard]] virtual size_t calcTotalLength() const = 0;

        /** The chain which starts the level, it has the transform to the next level. */
        [[nodiscard]] const HNREDataBase &hnreData(const size_t level) const { return chainData(levelRowStartChainIndices[level]); }

        [[nodiscard]] const HNREDataBase &hnreHighestData() const { return chainData(levelRowStartChainIndices.back()); }

        [[nodiscard]] dex hnreMergedPeriod() const { return hnreHighestData().mergedPeriod; }

        /** The index next to the last chain of the level row. */
        [[nodiscard]] size_t levelRowEndChainIndices(const size_t level) const {
            return level + 1 < levelRowStartChainIndices.size() ? levelRowStartChainIndices[level + 1] : chainCount();
        }

        /** The ratio between the periods of the last two rows. */
        [[nodiscard]] dex hnreHighestPeriodMultiplier() const {
            const dex prevPeriod = hnreCount() == 1 ? dex::ONE : hnreData(hnreCount() - 2).mergedPeriod;
            return rff_math::try_normalized_value(hnreMergedPeriod() / prevPeriod);
        }

        /**
         * The radius of the view in the coordinates of the last row.
         * @param viewDcMax maximum dc of the view, it can be different from the generated one if the reference is reused
         */
        [[nodiscard]] dex calcHighestDcMax(const dex viewDcMax) const {
            return rff_math::try_normalized_value(hnreHighestData().levelDcMax * (viewDcMax / dcMax));
        }

        /** The number of rows. */
        [[nodiscard]] size_t hnreCount() const { return levelRowStartChainIndices.size(); }

        /** log10 of the largest transform between the levels, 0 if there is only one level. */
        [[nodiscard]] double hnreMaxLogTransform() const {
            double result = 0;
            for (size_t i = 0; i + 1 < hnreCount(); ++i) {
                result = std::max({result, rff_math::log10(hnreData(i).dcTransform.norm()),
                                   rff_math::log10(hnreData(i).dzTransform.norm())});
            }
            return result;
        }

        [[nodiscard]] fixed_point_complex hnreApproximateNucleusOffset(const int64_t exp10) const {
            fixed_point_complex off = hnreHighestData().mbNucleusOff.create_variant(exp10);
            auto temps = fixed_point_util::create_temps(exp10);
            for (size_t i = 0; i < hnreCount() - 1; ++i) {
                const complex<dex> transform0 = hnreData(i).dcTransform;
                fixed_point_complex transform(transform0.re, transform0.im, exp10);
                fixed_point_complex::div(off, off, transform, temps);
            }
            return off;
        }
    };

    template<Number Num>
    struct ReferenceData : ReferenceDataBase {
        /** Every chain in the processing order. */
        std::vector<HNREReferenceChain<Num>> hnreReferenceChains;

        explicit ReferenceData(FrtGeneralSettings generalSettings, FrtReferenceSettings refSettings,
                               fixed_point_complex &&c, dex dcMax, std::vector<HNREReferenceChain<Num>> &&hnreReferenceChains, HNREPeriodMat &&periodMat,
                               std::vector<size_t> &&levelChains) :
            ReferenceDataBase(std::move(generalSettings), std::move(refSettings), std::move(c), dcMax, std::move(periodMat),
                              std::move(levelChains)),
            hnreReferenceChains(std::move(hnreReferenceChains)) {}

        [[nodiscard]] size_t calcTotalLength() const override {
            size_t length = 0;
            for (auto &hnreData: hnreReferenceChains) {
                length += hnreData.getCompressedArray().size();
            }
            return length;
        }

        [[nodiscard]] const HNREDataBase &chainData(const size_t index) const override { return hnreReferenceChains[index]; }

        [[nodiscard]] size_t chainCount() const override { return hnreReferenceChains.size(); }
    };

} // namespace merutilm::rff2
