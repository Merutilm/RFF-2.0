//
// Created by Merutilm on 11/26/26.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <functional>
#include <srpc-module/Data.hpp>

#include "../algorithm/ReferenceCheckpoint.hpp"
#include "../algorithm/ReferenceUtils.hpp"
#include "../calc/fixed_point_complex.hpp"
#include "../calc/srpc_types.hpp"

namespace merutilm::rff2 {

    template<Number Num>
    class HNREReferenceView;

    /**
     * A chain of the reference orbit, processed in the same level.
     * A new chain is created whenever the level is changed.
     *
     * Row n of the period matrix starts from the origin of level n, so the first chain of the row also starts level n.
     * It has the transform to level n+1, because one step of level n+1 is same as the entire period of row n.
     */
    struct HNREDataBase {
        /** The row of the period matrix which is being generated, same as the level it belongs to. */
        size_t levelRow = 0;
        /** The column of the period matrix which counts the steps of this chain, the level where it is processed. */
        size_t levelCol = 0;
        std::vector<itt::ref> generatedPeriods;
        std::vector<ReferenceCheckpoint> checkpoints;

        // only for the first chain of the row, the others are not used
        fixed_point_complex inputC{};
        fixed_point_complex mbNucleus{};
        fixed_point_complex mbNucleusOff{};
        fixed_point_complex nextCInput{};
        fixed_point_complex fzgAn{};

        complex<dex> dcTransform;
        complex<dex> dzTransform;

        double logW4Norm = 0;
        /** maximum dc of the view in the coordinate of the level */
        dex levelDcMax;
        dex mergedPeriod;

        /** A step of level n+1 is not interfered if |z|^2 * interferenceRatio is small enough. */
        dex interferenceRatio;
        /** maximum value of |A| / |z|^2 in this row, in the coordinate of the upper level. Same as interferenceRatio. */
        dex fpgAnRatio;
        /** maximum value of (dz radius) / |z|^2 in this row. */
        dex fpgRatio;

        HNREDataBase() = default;

        explicit HNREDataBase(const size_t levelRow, const size_t levelCol, std::vector<itt::ref> &&generatedPeriods,
                              std::vector<ReferenceCheckpoint> &&checkpoints) :
            levelRow(levelRow), levelCol(levelCol), generatedPeriods(std::move(generatedPeriods)),
            checkpoints(std::move(checkpoints)) {}

        virtual ~HNREDataBase() = default;
        HNREDataBase(const HNREDataBase &) = default;
        HNREDataBase &operator=(const HNREDataBase &) = default;
        HNREDataBase(HNREDataBase &&) = default;
        HNREDataBase &operator=(HNREDataBase &&) = default;

        itt::ref longestPeriod() const {
            return generatedPeriods.back();
        }

        /** Defines the transform to the next level, the entire row must be processed before it is called. */
        void connect(fixed_point_complex &z, fixed_point_complex &c, fixed_point_complex &fzgAnArb,
                     const complex<dex> &fpgBn, const double logW4Norm, const dex levelDcMax, const dex mergedPeriod,
                     const dex maxAnDivZ, const dex maxAnDivZ2, const dex fpgRatio, const int64_t exp10,
                     std::array<fixed_point_decimal, fixed_point_util::TEMPS_COUNT> &temps) {
            inputC = c;
            this->logW4Norm = logW4Norm;
            this->levelDcMax = levelDcMax;
            this->mergedPeriod = mergedPeriod;
            this->fpgRatio = fpgRatio;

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

        /**
         * Reads z_1, z_2, ... until the period, except for z at the period.
         * @param visitor returns false to stop
         */
        virtual void visitOrbit(const std::function<bool(itt::ref, const complex<dex> &)> &visitor) const = 0;
    };

    // HNRE (Hierarchical Nested Reference Estimation) Info
    template<Number Num>
    struct HNREReferenceChain : HNREDataBase, SRPC::Data<itt::ref, complex<Num>> {

        Num dcMaxAdjusted;
        /** The reference at the end of the chain, z of the next chain starts from this. */
        complex<Num> lastZ = complex<Num>::ZERO;

        HNREReferenceChain() = default;

        explicit HNREReferenceChain(SRPC::Data<itt::ref, complex<Num>> &&data, const size_t levelRow, const size_t levelCol,
                                   std::vector<itt::ref> &&generatedPeriods, const Num dcMaxAdjusted,
                                   std::vector<ReferenceCheckpoint> &&checkpoints) :
            HNREDataBase(levelRow, levelCol, std::move(generatedPeriods), std::move(checkpoints)),
            SRPC::Data<itt::ref, complex<Num>>(std::move(data)), dcMaxAdjusted(dcMaxAdjusted),
            lastZ(makeReferenceView().get(longestPeriod())) {}

        [[nodiscard]] const std::vector<complex<Num>> &getCompressedArray() const {
            return SRPC::Data<itt::ref, complex<Num>>::compressedArray;
        }
        [[nodiscard]] const ReferenceCompressor &getCompressor() const {
            return SRPC::Data<itt::ref, complex<Num>>::compressor;
        }

        [[nodiscard]] HNREReferenceView<Num> makeReferenceView() const;

        void visitOrbit(const std::function<bool(itt::ref, const complex<dex> &)> &visitor) const override {
            auto view = makeReferenceView();
            view.next();
            bool running = true;
            for (itt::ref i = 1; running && i < longestPeriod(); ++i) {
                running = visitor(i, complex<Num>::safe_wrap(view.get()));
                view.next();
            }
        }
    };
} // namespace merutilm::rff2
