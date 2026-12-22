//
// Created by Merutilm on 11/9/26.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include "../calc/iteration_types.hpp"
#include "../data/MPAData.hpp"
#include "HNREReferenceView.hpp"
#include "MPAUtils.hpp"
#include "PA.h"
#include <srpc-module/Cursor.hpp>
namespace merutilm::rff2 {


    template<Number Num>
    class HNREMPAView : public SRPC::Cursor<itt::ref> {
        const HNREMPAData<Num> &data;
        size_t nextExpectedRefIteration = 0;
        size_t pulledTableSize;

        std::vector<itt::ref> itCount;
        std::vector<itt::ref> itCountLim;

    public:
        explicit HNREMPAView(const HNREMPAData<Num> &data);

        void reset() {
            Cursor::reset();
            nextExpectedRefIteration = 1;

            if (!compressor.empty()){
                std::ranges::fill(itCount, 0);
                std::ranges::copy(data.info.tablePeriods, itCountLim.begin());
            }
        }

        /** @param maxSkip the longer approximations are not used */
        [[nodiscard]] const PA<Num> *lookup(HNREReferenceView<Num> &referenceView, itt::ref refIteration,
                                            const complex<Num> &dz, itt::ref maxSkip) noexcept;

        [[nodiscard]] bool hasNthNext(size_t level) const;

    private:
        [[nodiscard]] const PA<Num> *uLookup(HNREReferenceView<Num> &referenceView, itt::ref refIteration,
                                             complex<Num> dz, itt::ref maxSkip) noexcept;
        [[nodiscard]] const PA<Num> *cLookup(HNREReferenceView<Num> &referenceView, itt::ref refIteration,
                                             complex<Num> dz, itt::ref maxSkip) noexcept;

        /** the number of the levels which are not longer than maxSkip, at least 1. */
        [[nodiscard]] static size_t countUsableLevels(const auto &table, const itt::ref maxSkip) {
            size_t levels = table.size();
            while (levels > 1 && table[levels - 1].skip > maxSkip) {
                --levels;
            }
            return levels;
        }

        void nextPulledTableIndex();

        void jumpPulledTableIndex(size_t level);

        void jumpReference(HNREReferenceView<Num> &referenceView, itt::ref skip);

        void measureLevelCount(size_t startLevel);
    };

    template<Number Num>
    HNREMPAView<Num>::HNREMPAView(const HNREMPAData<Num> &data) :
        Cursor(data.info.pulledMPACompressor), data(data) {
        pulledTableSize =
                MPAIndexMapperUtils::iterationToPulledTableIndex(data.info, data.info.tablePeriods.back() + 1);
        if (!compressor.empty()) {
            itCount = data.info.tablePeriods;
            itCountLim = data.info.tablePeriods;
        }
        reset();
    }

    template<Number Num>
    const PA<Num> *HNREMPAView<Num>::lookup(HNREReferenceView<Num> &referenceView, const itt::ref refIteration,
                                            const complex<Num> &dz, const itt::ref maxSkip) noexcept {
        if (compressor.empty()) {
            return uLookup(referenceView, refIteration, dz, maxSkip);
        } else {
            return cLookup(referenceView, refIteration, dz, maxSkip);
        }
    }

    template<Number Num>
    bool HNREMPAView<Num>::hasNthNext(const size_t level) const {
        return originalIndex + data.info.skippableIterationCounts[level] < pulledTableSize;
    }


    template<Number Num>
    const PA<Num> *HNREMPAView<Num>::uLookup(HNREReferenceView<Num> &referenceView, const itt::ref refIteration,
                                             const complex<Num> dz, const itt::ref maxSkip) noexcept {
        if (refIteration == 0 || !data.pool) {
            return nullptr;
        }

        const MPAIndexMapper mapper = MPAUtils::uGetFlattenIndexMapper(data, refIteration);
        if (mapper.mapped == UINT64_MAX) {
            return nullptr;
        }

        MPAUtils::debugCheckMPAFromMapper(data.pool->mpaTable.sizeUsed, mapper.mapped, data.info.tablePeriods.size(),
                                          mapper.generatedLevels);

        const auto table = MPAUtils::getMPAFromMapper<Num>(data, mapper);
        const Num r = dz.max();

        const PA<Num> *pa = nullptr;

        // This table cannot be empty because the pre-processing is done.
        pa = &table.front();

        if (pa->skip <= maxSkip && pa->isValid(r)) {
            for (size_t j = countUsableLevels(table, maxSkip); j > 1; --j) {
                if (const PA<Num> *test = &table[j - 1]; test->isValid(r)) {
                    pa = test;
                    break;
                }
            }
            referenceView.setIndex(refIteration + pa->skip); // O(1)
            return pa;
        }
        return nullptr;
    }

    template<Number Num>
    const PA<Num> *HNREMPAView<Num>::cLookup(HNREReferenceView<Num> &referenceView, const itt::ref refIteration,
                                             const complex<Num> dz, const itt::ref maxSkip) noexcept {
        if (refIteration == 0) {
            reset();
            return nullptr;
        }
        if (!data.pool || nextExpectedRefIteration != refIteration) {
            return nullptr;
        }


#ifndef NDEBUG
        auto [mapped, generatedLevels] =
                MPAIndexMapperUtils::iterationToPulledTableIndexMapper(data.info, refIteration);

        assert(mapped == originalIndex);
        const auto compressed = SRPC::Utils::compress(data.info.pulledMPACompressor, originalIndex);
        assert(compressed == refIndex);
#endif
        const MPAIndexMapper mapper = MPAUtils::cGetFlattenIndexMapperFromCompressedPulledIndex(data, refIndex);
        assert(generatedLevels == mapper.generatedLevels);

        if (mapper.mapped == UINT64_MAX) {
            nextPulledTableIndex();
            return nullptr;
        }

        MPAUtils::debugCheckMPAFromMapper(data.pool->mpaTable.sizeUsed, mapper.mapped, data.info.tablePeriods.size(),
                                          mapper.generatedLevels);

        const auto table = MPAUtils::getMPAFromMapper<Num>(data, mapper);
        const Num r = dz.max();

        const PA<Num> *pa = nullptr;

        // This table cannot be empty because the pre-processing is done.
        pa = &table.front();

        if (pa->skip <= maxSkip && pa->isValid(r)) {
            for (size_t j = countUsableLevels(table, maxSkip); j > 1; --j) {
                const size_t level = j - 1;
                const PA<Num> *test = &table[level];
                if (test->isValid(r)) {
                    pa = test;
                    if (hasNthNext(level)) {
                        jumpPulledTableIndex(level);
                    }
                    break;
                }
            }
            jumpReference(referenceView, pa->skip);
            return pa;
        }

        if (hasNthNext(0))
            nextPulledTableIndex();
        return nullptr;
    }

    template<Number Num>
    void HNREMPAView<Num>::nextPulledTableIndex() {
#ifndef NDEBUG
        assert(data.info.pulledMPACompressor.size() > 0);
        assert(itCount[0] == 0);
        assert(itCountLim[0] == data.info.tablePeriods[0]);
        assert(itCount.size() > 0);
#endif

        nextExpectedRefIteration += data.info.tablePeriods[0];
        itCount[0] = data.info.tablePeriods[0]; // next pulled mpa sequence
        measureLevelCount(0);
        next(); // SRPC::Cursor::originalIndex is equal to pulledTableIndex
    }


    template<Number Num>
    void HNREMPAView<Num>::jumpPulledTableIndex(const size_t level) {

#ifndef NDEBUG
        for (size_t i = 0; i <= level; ++i) {
            assert(itCount[i] == 0);
            assert(itCountLim[i] == data.info.tablePeriods[i]);
        }
        assert(itCount.size() > 0);
#endif
        nextExpectedRefIteration += data.info.tablePeriods[level];
        itCount[level] = data.info.tablePeriods[level]; // sequence jumping
        measureLevelCount(level);
        if (originalIndex == 0) {
            originalIndex = data.info.skippableIterationCounts[level];
            refIndex = data.info.compressedSkippableIterationCounts[level];
            startedUnitCount = data.info.compressionUnitCounts[level];
        } else
            jump(data.info.skippableIterationCounts[level]);
    }
    template<Number Num>
    void HNREMPAView<Num>::jumpReference(HNREReferenceView<Num> &referenceView, itt::ref skip) {
        if (skip == data.info.tablePeriods.back() - MPAUtils::PERTURBATION_REQ) {
            referenceView.endpoint();
        } else
            referenceView.jump(skip);
    }

    template<Number Num>
    void HNREMPAView<Num>::measureLevelCount(const size_t startLevel) {
        assert(itCount.size() > 0);
        const auto &tablePeriods = data.info.tablePeriods;

        size_t level = startLevel;
        while (level < tablePeriods.size() - 1 && itCount[level] == itCountLim[level]) {
            itCount[level + 1] += itCount[level];
            ++level;
        }

        size_t levelCount = 0;
        while (level > 0) {
            --level;
            itCountLim[level] = std::min(tablePeriods[level], itCountLim[level + 1] - itCount[level + 1]);
            itCount[level] = 0;
            levelCount += (itCountLim[level] == tablePeriods[level]);
        }


        if (levelCount == 0) {
            assert(itCountLim[0] > 0);
            itCount[0] = itCountLim[0];
            nextExpectedRefIteration += itCountLim[0];
            measureLevelCount(0);
        }
    }

    template<Number Num>
    HNREMPAView<Num> HNREMPAData<Num>::makeMPAView() const {
        return HNREMPAView<Num>(*this);
    }

} // namespace merutilm::rff2
