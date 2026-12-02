//
// Created by Merutilm on 11/26/26.
//

#pragma once
#include "../algorithm/ReferenceUtils.hpp"
#include "../algorithm/srpc_module/SRPCData.hpp"
#include "../calc/fixed_point_complex.hpp"
namespace merutilm::rff2 {

    template<Number Num>
    class HNREReferenceView;

    struct HNREDataBase {
        fixed_point_complex mbNucleus{};
        fixed_point_complex mbNucleusOffApprox{};
        std::vector<itt::ref> generatedPeriods;

        dex prevMergedPeriod;
        dex mergedPeriod;

        complex<dex> dcTransform;
        complex<dex> dzTransform;
        fixed_point_complex hnreNextCInput{};


        HNREDataBase() = default;

        explicit HNREDataBase(std::vector<itt::ref> &&generatedPeriods, const dex prevMergedPeriod, const dex mergedPeriod) :
            generatedPeriods(std::move(generatedPeriods)), prevMergedPeriod(prevMergedPeriod), mergedPeriod(mergedPeriod) {}

        itt::ref longestPeriod() const {
            return generatedPeriods.back();
        }
    };

    // HNRE (Hierarchical Nested Reference Estimation) Info
    template<Number Num>
    struct HNREReferenceData : HNREDataBase, SRPCData<itt::ref, complex<Num>> {

        Num dcMaxAdjusted;

        HNREReferenceData() = default;

        explicit HNREReferenceData(SRPCData<itt::ref, complex<Num>> &&data, fixed_point_complex &nucleus,
                                   fixed_point_complex &nucleusOffApprox, const complex<dex> &fzgAn, const complex<dex> &fpgBn,
                                   fixed_point_complex &nextCInput,
                                   std::vector<itt::ref> &&generatedPeriods, const dex prevMergedPeriod, const dex mergedPeriod,
                                   const Num dcMaxAdjusted) :
            HNREDataBase(std::move(generatedPeriods), prevMergedPeriod, mergedPeriod), SRPCData<itt::ref, complex<Num>>(std::move(data)), dcMaxAdjusted(dcMaxAdjusted){

            mbNucleus = nucleus;
            mbNucleusOffApprox = nucleusOffApprox;

            dcTransform = fzgAn * fpgBn;
            dzTransform = fzgAn;
            hnreNextCInput = nextCInput;
        }

        [[nodiscard]] const std::vector<complex<Num>> &getCompressedArray() const {
            return SRPCData<itt::ref, complex<Num>>::compressedArray;
        }
        [[nodiscard]] const ReferenceCompressor &getCompressor() const {
            return SRPCData<itt::ref, complex<Num>>::compressor;
        }

        [[nodiscard]] HNREReferenceView<Num> makeReferenceView() const;
    };
} // namespace merutilm::rff2
