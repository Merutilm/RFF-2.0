//
// Created by Merutilm on 11/26/26.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <functional>
#include <srpc-module/Data.hpp>

#include "../algorithm/ReferenceCheckpoint.hpp"
#include "../calc/fixed_point_complex.hpp"
#include "../calc/srpc_types.hpp"

namespace merutilm::rff2 {

    template<Number Num>
    class HNREReferenceView;

    /**
     * A segment of the reference orbit, processed in the same level.
     * A new segment is created whenever the level is changed.
     */
    struct HNREDataBase {
        size_t row = 0;
        size_t level = 0;
        std::vector<itt::ref> generatedPeriods;
        std::vector<ReferenceCheckpoint> checkpoints;


        HNREDataBase() = default;

        explicit HNREDataBase(const size_t row, const size_t level, std::vector<itt::ref> &&generatedPeriods,
                              std::vector<ReferenceCheckpoint> &&checkpoints) :
            row(row), level(level), generatedPeriods(std::move(generatedPeriods)), checkpoints(std::move(checkpoints)) {
        }

        virtual ~HNREDataBase() = default;
        HNREDataBase(const HNREDataBase &) = default;
        HNREDataBase &operator=(const HNREDataBase &) = default;
        HNREDataBase(HNREDataBase &&) = default;
        HNREDataBase &operator=(HNREDataBase &&) = default;

        itt::ref longestPeriod() const {
            return generatedPeriods.back();
        }

        /**
         * Reads z_1, z_2, ... until the period, except for z at the period.
         * @param visitor returns false to stop
         */
        virtual void visitOrbit(const std::function<bool(itt::ref, const complex<dex> &)> &visitor) const = 0;
    };

    // HNRE (Hierarchical Nested Reference Estimation) Info
    template<Number Num>
    struct HNREReferenceData : HNREDataBase, SRPC::Data<itt::ref, complex<Num>> {

        Num dcMaxAdjusted;

        HNREReferenceData() = default;

        explicit HNREReferenceData(SRPC::Data<itt::ref, complex<Num>> &&data, const size_t row, const size_t level,
                                   std::vector<itt::ref> &&generatedPeriods, const Num dcMaxAdjusted,
                                   std::vector<ReferenceCheckpoint> &&checkpoints) :
            HNREDataBase(row, level, std::move(generatedPeriods), std::move(checkpoints)),
            SRPC::Data<itt::ref, complex<Num>>(std::move(data)), dcMaxAdjusted(dcMaxAdjusted) {}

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
