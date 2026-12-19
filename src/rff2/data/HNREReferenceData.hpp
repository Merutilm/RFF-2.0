//
// Created by Merutilm on 11/26/26.
//

#pragma once
#include <srpc-module/Data.hpp>

#include "../algorithm/ReferenceCheckpoint.hpp"
#include "../algorithm/ReferenceUtils.hpp"
#include "../calc/fixed_point_complex.hpp"
#include "../calc/srpc_types.hpp"

namespace merutilm::rff2 {

    template<Number Num>
    class HNREReferenceView;

    struct HNREDataBase {
        fixed_point_complex inputC{};
        fixed_point_complex mbNucleus{};
        fixed_point_complex mbNucleusOff{};
        std::vector<itt::ref> generatedPeriods;

        dex prevMergedPeriod;
        dex mergedPeriod;

        complex<dex> dcTransform;
        complex<dex> dzTransform;
        double logW4Norm;
        fixed_point_complex nextCInput{};

        std::vector<ReferenceCheckpoint> checkpoints;


        HNREDataBase() = default;

        explicit HNREDataBase(std::vector<itt::ref> &&generatedPeriods, const dex prevMergedPeriod, const dex mergedPeriod, const double logW4Norm, std::vector<ReferenceCheckpoint> &&checkpoints) :
            generatedPeriods(std::move(generatedPeriods)), prevMergedPeriod(prevMergedPeriod), mergedPeriod(mergedPeriod), logW4Norm(logW4Norm), checkpoints(std::move(checkpoints)) {}

        itt::ref longestPeriod() const {
            return generatedPeriods.back();
        }
    };

    // HNRE (Hierarchical Nested Reference Estimation) Info
    template<Number Num>
    struct HNREReferenceData : HNREDataBase, SRPC::Data<itt::ref, complex<Num>> {

        Num dcMaxAdjusted;

        HNREReferenceData() = default;

        explicit HNREReferenceData(SRPC::Data<itt::ref, complex<Num>> &&data, fixed_point_complex &z,
                                   fixed_point_complex &c, fixed_point_complex &fzgAn, const complex<dex> &fpgBn, const double logW4Norm, const int64_t exp10,
                                   std::array<fixed_point_decimal, fixed_point_util::TEMPS_COUNT> &temps,
                                   std::vector<itt::ref> &&generatedPeriods, const dex prevMergedPeriod, const dex mergedPeriod,
                                   const Num dcMaxAdjusted, std::vector<ReferenceCheckpoint> &&checkpoints) :
            HNREDataBase(std::move(generatedPeriods), prevMergedPeriod, mergedPeriod, logW4Norm, std::move(checkpoints)), SRPC::Data<itt::ref, complex<Num>>(std::move(data)), dcMaxAdjusted(dcMaxAdjusted) {
            inputC = c;
            mbNucleusOff.set_exp10(exp10);
            mbNucleus.set_exp10(exp10);
            nextCInput.set_exp10(exp10);

            fzgAn.set_exp10(exp10);
            z.set_exp10(exp10);
            c.set_exp10(exp10);

            for (auto &temp: temps) {
                temp.set_exp10(exp10, false);
            }

            auto fzgAn0 = static_cast<complex<dex>>(fzgAn);

            dcTransform = complex<dex>::safe_wrap(fzgAn0 * fpgBn);
            dzTransform = complex<dex>::safe_wrap(fzgAn0);

            ReferenceUtils::calcCenterOffset(mbNucleusOff, z, fixed_point_complex(fpgBn.re, fpgBn.im, exp10), temps);

            fixed_point_complex::mul(nextCInput, fzgAn, z, temps);
            fixed_point_complex::add(mbNucleus, c, mbNucleusOff);
        }

        [[nodiscard]] const std::vector<complex<Num>> &getCompressedArray() const {
            return SRPC::Data<itt::ref, complex<Num>>::compressedArray;
        }
        [[nodiscard]] const ReferenceCompressor &getCompressor() const {
            return SRPC::Data<itt::ref, complex<Num>>::compressor;
        }

        [[nodiscard]] HNREReferenceView<Num> makeReferenceView() const;
    };
} // namespace merutilm::rff2
