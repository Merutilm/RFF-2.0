//
// Created by Merutilm on 11/9/26.
//

#pragma once
#include "../algorithm/ReferenceCheckpoint.hpp"
#include "../algorithm/srpc_module/SRPCDataView.hpp"
#include "../calc/iteration_types.hpp"
#include "../settings/FrtGeneralSettings.hpp"
#include "../settings/FrtReferenceSettings.hpp"
#include "HNREReferenceData.hpp"
namespace merutilm::rff2 {

    template<Number Num>
    class HNREReferenceView;

    struct ReferenceDataBase {
        FrtGeneralSettings generalSettings;
        FrtReferenceSettings refSettings;
        fixed_point_complex c;

        std::vector<ReferenceCheckpoint> highestHNRECheckpoints;

        ReferenceDataBase() = default;

        explicit ReferenceDataBase(FrtGeneralSettings generalSettings, FrtReferenceSettings refSettings,
                                   fixed_point_complex &&c,
                                   std::vector<ReferenceCheckpoint> &&highestHNRECheckpoints) :
            generalSettings(std::move(generalSettings)), refSettings(std::move(refSettings)), c(std::move(c)),
        highestHNRECheckpoints(std::move(highestHNRECheckpoints)) {}

        virtual ~ReferenceDataBase() = default;

        [[nodiscard]] virtual itt::ref calcPeriod() const = 0;

        [[nodiscard]] virtual const HNREDataBase &hnreHighestData() const = 0;

        [[nodiscard]] virtual fixed_point_complex hnreCalcNucleusOffset(int64_t exp10) const = 0;

        [[nodiscard]] virtual size_t calcTotalLength() const = 0;

        [[nodiscard]] virtual size_t hnreCount() const = 0;

        [[nodiscard]] virtual dex hnreHighestTransformedScale() const = 0;
    };

    template<Number Num>
    struct ReferenceData : ReferenceDataBase {
        std::vector<HNREReferenceData<Num>> hnreList;

        explicit ReferenceData(FrtGeneralSettings generalSettings, FrtReferenceSettings refSettings,
                               fixed_point_complex &&c, std::vector<HNREReferenceData<Num>> &&hnreList,
                               std::vector<ReferenceCheckpoint> &&highestHNRECheckpoints) :
            ReferenceDataBase(std::move(generalSettings), std::move(refSettings), std::move(c),
                              std::move(highestHNRECheckpoints)),
            hnreList(std::move(hnreList)) {}

        [[nodiscard]] size_t calcTotalLength() const override {
            size_t length = 0;
            for (auto &hnreData: hnreList) {
                length += hnreData.getCompressedArray().size();
            }
            return length;
        }

        [[nodiscard]] itt::ref calcPeriod() const override {
            itt::ref period = 1;
            for (auto &hnreData: hnreList) {
                period *= hnreData.generatedPeriods.back();
            }
            return period;
        }

        [[nodiscard]] const HNREDataBase &hnreHighestData() const override { return hnreList.back(); }

        [[nodiscard]] fixed_point_complex hnreCalcNucleusOffset(const int64_t exp10) const override {
            fixed_point_complex off = hnreList.back().mbNucleusOff.create_variant(exp10);
            auto temps = fixed_point_util::create_temps(exp10);
            for (size_t i = 0; i < hnreList.size() - 1; ++i) {
                const complex<dex> transform0 = hnreList[i].dcTransform;
                fixed_point_complex transform(transform0.re, transform0.im, exp10);
                fixed_point_complex::div(off, off, transform, temps);
            }
            return off;
        }


        [[nodiscard]] size_t hnreCount() const override { return hnreList.size(); }

        [[nodiscard]] dex hnreHighestTransformedScale() const override {
            return dex(hnreList.back().scale);
        }
    };

} // namespace merutilm::rff2
