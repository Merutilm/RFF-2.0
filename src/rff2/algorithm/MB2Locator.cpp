//
// Created by Merutilm on 9/26/26.
// Sensitivity-Tapered Multiple Shooting (STMS) Algorithm by GPT-6 Astra on 2026-09-10
// Re-Implemented by Merutilm on 2026-09-13
// HNRE level-down chain optimization by Claude Opus 5.5 on 2026-12-05
// Implemented by Merutilm on 2026-12-05
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#include "MB2Locator.hpp"

#include "../calc/iteration_types.hpp"

namespace merutilm::rff2 {

    MB2Locator::MB2Locator(const ParallelRenderState &state, const MB2RenderDataBase &data,
                           const ExpLocatorSettings &locSettings, FnListeners::FnLocatingMB2W &&fnLocatingMB2W) :
        state(state), reference(*data.getReference()), locSettings(locSettings),
        threads(data.fractalSettings.general.threads), fnLocatingMB2W(std::move(fnLocatingMB2W)) {}

    void MB2Locator::initRows() {
        rows.clear();
        partitions.clear();
        exp10 = Perturbator::logZoomToExp10(reference.generalSettings.logZoom);
        for (const HNRERowData &data: reference.hnreRows) {
            LocateRow &row = rows.emplace_back();
            row.c = data.inputC;
            for (size_t i = 0; i < data.segmentCount; ++i) {
                const HNREDataBase &segment = reference.segmentData(data.firstSegment + i);
                row.checkpoints.insert(row.checkpoints.end(), segment.checkpoints.begin(), segment.checkpoints.end());
                row.checkpointLevels.resize(row.checkpoints.size(), segment.level);
            }
            // the last z must be in the coordinate of the row, solveLevelTransform() will fill the difference
            if (row.checkpointLevels.back() != rows.size() - 1) {
                row.checkpoints.emplace_back(fixed_point_complex(0.0, 0.0, -1), 0, complex<dex>::ONE);
                row.checkpointLevels.push_back(rows.size() - 1);
            }

            row.checkpointTranslations.resize(row.checkpoints.size());
            row.blockResults.resize(row.checkpoints.size() - 1);
            row.approxAmplitudes.resize(row.blockResults.size());
            for (uint32_t i = 0; i < row.blockResults.size(); ++i) {
                row.blockResults[i].an = fixed_point_complex(row.checkpoints[i + 1].fzgAn, exp10);
                if (!row.isLevelTransform(i))
                    partitions.emplace_back(rows.size() - 1, i);
            }
        }
        for (size_t i = rows.size() - 1; i > 0; --i) {
            rows[i - 1].logScale = rows[i].logScale - rff_math::log10(reference.hnreRows[i - 1].dcTransform.norm());
        }
    }


    int64_t MB2Locator::calcPartitionExp10(const int64_t aimExp10, const int64_t cutDigitCount) const {
        const int64_t srcExp10 = aimExp10 / 2;
        const int64_t dcCurrExp10 = history.dcExp10;

        // The radius of Newton's method can be larger than the estimated value.
        const int64_t radiusExp10 = std::max(srcExp10, history.newtonRadiusExp10);
        const int64_t exp10Decrement = std::max(
                {static_cast<int64_t>(1), srcExp10 - dcCurrExp10, (srcExp10 + radiusExp10 * 3) / 4 - dcCurrExp10});

        // magic number 3 and 64 is experimental, appropriate value is unknown.
        // magic number 4 in latter is double-step behind newton precision.
        return locSettings.burst ? std::max(srcExp10 - exp10Decrement * 3 + cutDigitCount - 64, aimExp10)
                                 : std::max(srcExp10 - exp10Decrement * 4, aimExp10);
    }

    int64_t MB2Locator::calcLowExp10(const BlockResult &blockResult, const int64_t aimExp10,
                                     const int64_t blockExp10) const {
        // The value is multiplied by dc, so the digits of dc are not required.
        // If z or an is smaller than 1 in the partition, the same number of digits is lost.
        if (!blockResult.minFactorExp10)
            return blockExp10;
        const int64_t lowExp10 = calcPartitionExp10(aimExp10, 0) - history.dcExp10 + *blockResult.minFactorExp10;
        return std::clamp(lowExp10 - Constants::Fractal::EXP10_ADDITION, blockExp10,
                          std::max(blockExp10, -Constants::Fractal::EXP10_ADDITION));
    }

    PartitionStatus MB2Locator::processPartition(const LocatePartition &partition, const int64_t aimExp10,
                                                 ThreadTempCache &cache) {

        const auto &[rowIndex, blockIndex] = partition;
        LocateRow &row = rows[rowIndex];
        const LocateRow &levelRow = rows[row.checkpointLevels[blockIndex]];
        const ReferenceCheckpoint &currentCheckpoint = row.checkpoints[blockIndex];
        const ReferenceCheckpoint &nextCheckpoint = row.checkpoints[blockIndex + 1];
        auto &blockResult = row.blockResults[blockIndex];

        const itt::ref startIteration = currentCheckpoint.refIteration;
        const itt::ref endIteration = nextCheckpoint.refIteration;


        const int64_t cutDigitCount = getCutDigitCount(row.approxAmplitudes[blockIndex]);
        const int64_t partitionExp10 = calcPartitionExp10(aimExp10, cutDigitCount);
        // the lower level requires more digits because its dc is smaller
        const int64_t blockExp10 = partitionExp10 + static_cast<int64_t>(std::floor(levelRow.logScale));
        const int64_t lowExp10 = calcLowExp10(blockResult, aimExp10, blockExp10);
        // C of the next row is defined by an, but the last row requires only the slope.
        const bool lastRow = rowIndex == rows.size() - 1;
        // After the escape, the number of digits is doubled at every iteration.
        // It must be stopped before the integer part becomes longer than the decimal part.
        const dex escapeRadius = locSettings.burst ? dex(1e8) : rff_math::exp10(-static_cast<double>(blockExp10));

        int64_t currentExp10 = blockExp10;
        cache.z = currentCheckpoint.z;
        cache.zExpected = nextCheckpoint.z;
        const fixed_point_complex &center = levelRow.c;
        cache.c = center;
        fixed_point_complex &z = cache.z;
        fixed_point_complex &zExpected = cache.zExpected;
        fixed_point_complex &c = cache.c;
        z.set_exp10(currentExp10);
        c.set_exp10(currentExp10);
        for (auto &t: cache.temps) {
            t.set_exp10(currentExp10);
        }

        auto &an = blockResult.an;
        auto &bn = blockResult.bn;
        an.one();
        bn.zero();
        an.set_exp10(lastRow ? lowExp10 : currentExp10);
        bn.set_exp10(lowExp10);
        blockResult.anSlopeZ.zero();
        blockResult.anSlopeC.zero();
        for (fixed_point_complex *const v: {&blockResult.anSlopeZ, &blockResult.anSlopeC, &cache.lowTemp}) {
            v->set_exp10(lowExp10);
        }
        for (auto &t: cache.lowTemps) {
            t.set_exp10(lowExp10, false);
        }
        dex minFactor = dex::ONE;

        int64_t prevExp2div64 = 0;

        // An, Bn generation
        for (itt::ref iteration = startIteration; iteration < endIteration; ++iteration) {

            if (iteration % Constants::Fractal::HOTPATH_INTERRUPT_CHECK_INTERVAL && state.interruptRequested())
                return PartitionStatus::INTERRUPTED;

            cache.lowZ = z;
            cache.lowZ.set_exp10(lowExp10);

            // z is zero only at the start of the row
            if (iteration > 0 || blockIndex > 0) {
                if (lastRow) {
                    fixed_point_complex::mul(an, an, cache.lowZ, cache.lowTemps);
                } else {
                    stepAnSlopes(blockResult, blockIndex == 0, lowExp10, cache);
                    fixed_point_complex::mul(an, an, z, cache.temps);
                }
                fixed_point_complex::dbl(an, an);
                minFactor = std::min({minFactor, static_cast<complex<dex>>(z).max(), static_cast<complex<dex>>(an).max()});
            }

            fixed_point_complex::mul(bn, bn, cache.lowZ, cache.lowTemps);
            fixed_point_complex::dbl(bn, bn);
            bn.add_one();

            fixed_point_complex::sqr(z, z, cache.temps);
            fixed_point_complex::add(z, z, c);

            if (static_cast<complex<dex>>(z).max() > escapeRadius) {
                return PartitionStatus::ERROR_Z_ESCAPED;
            }

            // the code below is currently not working for specific location, i dont know why
            if (locSettings.burst) {
                const int64_t cutDigit = getCutDigitCount(static_cast<complex<dex>>(an));
                currentExp10 = std::min(static_cast<int64_t>(-1), blockExp10 + cutDigit);
                const int64_t exp2div64 = fixed_point_decimal::exp10_to_exp2div64(currentExp10);

                if (exp2div64 != prevExp2div64) {
                    z.set_exp10(currentExp10);
                    c = center;
                    c.set_exp10(currentExp10);
                    for (auto &t: cache.temps) {
                        t.set_exp10(currentExp10, false);
                    }
                    if (!lastRow)
                        an.set_exp10(currentExp10);
                    prevExp2div64 = exp2div64;
                }
            }
        }


        blockResult.minFactorExp10 = minFactor.is_zero() ? blockExp10 : getCutDigitCount({minFactor, dex::ZERO});
        zExpected.set_exp10(currentExp10);
        blockResult.residual.set_exp10(currentExp10);
        fixed_point_complex::sub(blockResult.residual, z, zExpected);
        return PartitionStatus::SUCCESS;
    }

    void MB2Locator::stepAnSlopes(BlockResult &blockResult, const bool zFixed, const int64_t lowExp10,
                                  ThreadTempCache &cache) {
        // an -> 2 * an * z
        auto &temps = cache.lowTemps;
        auto &anSlopeZ = blockResult.anSlopeZ;
        auto &anSlopeC = blockResult.anSlopeC;
        cache.lowAn = blockResult.an;
        cache.lowAn.set_exp10(lowExp10);

        if (!zFixed) {
            fixed_point_complex::mul(anSlopeZ, anSlopeZ, cache.lowZ, temps);
            fixed_point_complex::sqr(cache.lowTemp, cache.lowAn, temps);
            fixed_point_complex::add(anSlopeZ, anSlopeZ, cache.lowTemp);
            fixed_point_complex::dbl(anSlopeZ, anSlopeZ);
        }
        fixed_point_complex::mul(anSlopeC, anSlopeC, cache.lowZ, temps);
        fixed_point_complex::mul(cache.lowTemp, cache.lowAn, blockResult.bn, temps);
        fixed_point_complex::add(anSlopeC, anSlopeC, cache.lowTemp);
        fixed_point_complex::dbl(anSlopeC, anSlopeC);
    }

    PartitionStatus MB2Locator::processPartitions(const int64_t aimExp10, std::mutex &partitionPickerMutex, uint32_t &processedPartition,
                                                  ThreadTempCache &cache) {
        while (true) {
            uint32_t partitionIndex = 0;
            {
                std::scoped_lock lock(partitionPickerMutex);
                partitionIndex = processedPartition++;

                if (partitionIndex >= partitions.size()) {
                    return PartitionStatus::SUCCESS;
                }

                fnLocatingMB2W(progress->update(partitionIndex, static_cast<uint32_t>(partitions.size())));
            }

            const PartitionStatus result = processPartition(partitions[partitionIndex], aimExp10, cache);

            if (result != PartitionStatus::SUCCESS)
                return result;
        }
    }

    void MB2Locator::solveLevelTransform(LocateRow &row, const uint32_t blockIndex) {
        auto &temps = threadTempCaches[0].temps;
        BlockResult &blockResult = row.blockResults[blockIndex];
        fixed_point_complex &an = blockResult.an;
        const size_t start = row.checkpointLevels[blockIndex];
        const size_t end = row.checkpointLevels[blockIndex + 1];

        an.one();
        for (size_t i = std::min(start, end); i < std::max(start, end); ++i) {
            fixed_point_complex::mul(an, an, rows[i].fzgAn, temps);
        }
        if (start > end) {
            temp.one();
            fixed_point_complex::div(an, temp, an, temps);
        }
        fixed_point_complex::mul(blockResult.residual, row.checkpoints[blockIndex].z, an, temps);
        fixed_point_complex::sub(blockResult.residual, blockResult.residual, row.checkpoints[blockIndex + 1].z);
    }

    void MB2Locator::translateAn(const LocateRow &row, const uint32_t blockIndex) {
        auto &temps = threadTempCaches[0].temps;
        const BlockResult &blockResult = row.blockResults[blockIndex];
        auto &[offset, slope] = anTranslation;

        if (row.isLevelTransform(blockIndex)) {
            const size_t start = row.checkpointLevels[blockIndex];
            const size_t end = row.checkpointLevels[blockIndex + 1];
            offset.zero();
            slope.zero();
            for (size_t i = std::min(start, end); i < std::max(start, end); ++i) {
                fixed_point_complex::add(offset, offset, rows[i].lnFzgAnTranslation.offset);
                fixed_point_complex::add(slope, slope, rows[i].lnFzgAnTranslation.slope);
            }
            if (start > end) {
                offset.neg();
                slope.neg();
            }
            fixed_point_complex::mul(offset, offset, blockResult.an, temps);
            fixed_point_complex::mul(slope, slope, blockResult.an, temps);
        } else {
            const LinearTranslation &z = row.checkpointTranslations[blockIndex];
            const LinearTranslation &c = rows[row.checkpointLevels[blockIndex]].cTranslation;
            fixed_point_complex::mul(offset, blockResult.anSlopeZ, z.offset, temps);
            fixed_point_complex::mul(temp, blockResult.anSlopeC, c.offset, temps);
            fixed_point_complex::add(offset, offset, temp);

            fixed_point_complex::mul(slope, blockResult.anSlopeZ, z.slope, temps);
            fixed_point_complex::mul(temp, blockResult.anSlopeC, c.slope, temps);
            fixed_point_complex::add(slope, slope, temp);
        }
    }

    void MB2Locator::translateBlock(LocateRow &row, const uint32_t blockIndex) {
        auto &temps = threadTempCaches[0].temps;
        const BlockResult &blockResult = row.blockResults[blockIndex];
        const LinearTranslation &curr = row.checkpointTranslations[blockIndex];
        LinearTranslation &next = row.checkpointTranslations[blockIndex + 1];

        fixed_point_complex::mul(next.offset, curr.offset, blockResult.an, temps);
        fixed_point_complex::add(next.offset, next.offset, blockResult.residual);
        fixed_point_complex::mul(next.slope, curr.slope, blockResult.an, temps);

        // z -> an * z, or z -> f(z, C)
        const bool levelTransform = row.isLevelTransform(blockIndex);
        const LinearTranslation &source =
                levelTransform ? anTranslation : rows[row.checkpointLevels[blockIndex]].cTranslation;
        const fixed_point_complex &scale = levelTransform ? row.checkpoints[blockIndex].z : blockResult.bn;

        fixed_point_complex::mul(temp, scale, source.offset, temps);
        fixed_point_complex::add(next.offset, next.offset, temp);
        fixed_point_complex::mul(temp, scale, source.slope, temps);
        fixed_point_complex::add(next.slope, next.slope, temp);
    }

    void MB2Locator::multiplyFzgAn(LocateRow &row, const fixed_point_complex &an) {
        // (A * an)' = A' * an + A * an'
        auto &temps = threadTempCaches[0].temps;
        auto &[offset, slope] = row.lnFzgAnTranslation;
        fixed_point_complex::mul(offset, offset, an, temps);
        fixed_point_complex::mul(temp, row.fzgAn, anTranslation.offset, temps);
        fixed_point_complex::add(offset, offset, temp);

        fixed_point_complex::mul(slope, slope, an, temps);
        fixed_point_complex::mul(temp, row.fzgAn, anTranslation.slope, temps);
        fixed_point_complex::add(slope, slope, temp);

        fixed_point_complex::mul(row.fzgAn, row.fzgAn, an, temps);
    }

    void MB2Locator::translateNextRow(const size_t rowIndex) {
        // C of the next row = A * z
        auto &temps = threadTempCaches[0].temps;
        const LocateRow &row = rows[rowIndex];
        LocateRow &next = rows[rowIndex + 1];
        auto &[offset, slope] = next.cTranslation;

        fixed_point_complex::add(temp, row.checkpoints.back().z, row.checkpointTranslations.back().offset);
        fixed_point_complex::mul(temp, temp, row.fzgAn, temps);

        fixed_point_complex::mul(offset, temp, row.lnFzgAnTranslation.offset, temps);
        fixed_point_complex::add(offset, offset, temp);
        fixed_point_complex::sub(offset, offset, next.c);

        fixed_point_complex::mul(slope, temp, row.lnFzgAnTranslation.slope, temps);
        fixed_point_complex::mul(temp, row.fzgAn, row.checkpointTranslations.back().slope, temps);
        fixed_point_complex::add(slope, slope, temp);

        next.logScale = rff_math::log10(static_cast<complex<dex>>(slope).norm());
    }

    void MB2Locator::linearizeRows() {
        for (size_t i = 0; i < rows.size(); ++i) {
            LocateRow &row = rows[i];
            const bool lastRow = i == rows.size() - 1;
            auto &[offset, slope] = row.lnFzgAnTranslation;
            row.checkpointTranslations.front().offset.zero();
            row.checkpointTranslations.front().slope.zero();
            row.fzgAn.one();
            offset.zero();
            slope.zero();

            for (uint32_t j = 0; j < row.blockResults.size(); ++j) {
                if (row.isLevelTransform(j))
                    solveLevelTransform(row, j);
                if (!lastRow || row.isLevelTransform(j))
                    translateAn(row, j);
                translateBlock(row, j);
                if (!lastRow)
                    multiplyFzgAn(row, row.blockResults[j].an);
            }
            if (!lastRow) {
                fixed_point_complex::div(offset, offset, row.fzgAn, threadTempCaches[0].temps);
                fixed_point_complex::div(slope, slope, row.fzgAn, threadTempCaches[0].temps);
                translateNextRow(i);
            }
        }
    }

    void MB2Locator::solveDc() {
        // z of the nucleus is zero at the end of the last row
        const LinearTranslation &last = rows.back().checkpointTranslations.back();
        fixed_point_complex::add(temp, rows.back().checkpoints.back().z, last.offset);
        temp.neg();
        fixed_point_complex::div(dc, temp, last.slope, threadTempCaches[0].temps);
    }

    void MB2Locator::applyTranslation(fixed_point_complex &value, const LinearTranslation &translation) {
        fixed_point_complex::mul(temp, dc, translation.slope, threadTempCaches[0].temps);
        fixed_point_complex::add(value, value, translation.offset);
        fixed_point_complex::add(value, value, temp);
    }

    void MB2Locator::applyTranslations() {
        for (LocateRow &row: rows) {
            applyTranslation(row.c, row.cTranslation);
            for (size_t i = 1; i < row.checkpoints.size(); ++i) {
                applyTranslation(row.checkpoints[i].z, row.checkpointTranslations[i]);
            }
        }
    }

    int64_t MB2Locator::getCutDigitCount(const complex<dex> &an) { return rff_math::log10_approx(an.max()); }
    void MB2Locator::prepareApproxAmplitudes() {
        for (LocateRow &row: rows) {
            complex<dex> an = complex<dex>::ONE;
            for (size_t i = 0; i < row.blockResults.size(); ++i) {
                row.approxAmplitudes[i] = an;
                an *= static_cast<complex<dex>>(row.blockResults[i].an);
                an = an.try_normalized_value();
            }
        }
    }

    void MB2Locator::setExp10(const int64_t newExp10) {
        exp10 = newExp10;
        temp.set_exp10(exp10);
        dc.set_exp10(exp10);
        anTranslation.offset.set_exp10(exp10);
        anTranslation.slope.set_exp10(exp10);

        for (LocateRow &row: rows) {
            row.c.set_exp10(exp10);
            row.fzgAn.set_exp10(exp10);
            row.lnFzgAnTranslation.offset.set_exp10(exp10);
            row.lnFzgAnTranslation.slope.set_exp10(exp10);
            row.cTranslation.offset.set_exp10(exp10);
            row.cTranslation.slope.set_exp10(exp10);

            for (ReferenceCheckpoint &checkpoint: row.checkpoints) {
                checkpoint.z.set_exp10(exp10);
            }
            for (auto &[offset, slope]: row.checkpointTranslations) {
                offset.set_exp10(exp10);
                slope.set_exp10(exp10);
            }
            for (auto &[residual, an, bn, anSlopeZ, anSlopeC, minFactorExp10]: row.blockResults) {
                residual.set_exp10(exp10);
                an.set_exp10(exp10);
                bn.set_exp10(exp10);
                anSlopeZ.set_exp10(exp10);
                anSlopeC.set_exp10(exp10);
            }
        }
        for (ThreadTempCache &cache: threadTempCaches) {
            for (auto &t: cache.temps) {
                t.set_exp10(exp10, false);
            }
        }
    }

    bool MB2Locator::checkAndUpdateHistory(const int64_t dcCurrExp10, const dex error) {
        const int64_t prevExp10 = history.dcExp10;
        history.dcExp10 = dcCurrExp10;
        // Newton's method : (new dc) = dc^2 / radius. The radius is underestimated if dc is limited by the precision.
        if (!history.minError.is_zero())
            history.newtonRadiusExp10 = std::max(history.newtonRadiusExp10, prevExp10 * 2 - dcCurrExp10);

        // The distance is not a proper criterion, because it is almost constant if the nucleus is too far.
        // The error decreases by 1/e at every step in that case, but it can be increased temporarily near the nucleus.
        if (history.minError.is_zero() || error * dex(2) < history.minError) {
            history.minError = error;
            history.stagnantSteps = 0;
        } else {
            ++history.stagnantSteps;
        }
        if (history.stagnantSteps >= MAX_STAGNANT_STEPS || dcCurrExp10 - prevExp10 > 10) {
            if (locSettings.burst) {
                vkh::logger::log_err("Failed to locate minibrot using 'Burst-locate'. Please uncheck the “Use "
                                     "Burst-locate” box and try again.");
                return false;
            } else {
                vkh::logger::log_err(
                        "Failed to locate minibrot. it might be a bug! please report this issue to developer.");
                return false;
            }
        }
        return true;
    }

    void MB2Locator::solvePartitionsParallel(const int64_t aimExp10) {


        std::vector<std::unique_ptr<std::jthread>> threadPool(threads);
        // ReSharper disable once CppTooWideScope
        std::mutex partitionPickerMutex;
        // ReSharper disable once CppTooWideScope
        uint32_t processedPartition = 0;


        for (uint32_t i = 0; i < threadPool.size(); ++i) {
            threadPool[i] = std::make_unique<std::jthread>(
                    [this, aimExp10, &partitionPickerMutex, &processedPartition, i] {
                        status[i] = processPartitions(aimExp10, partitionPickerMutex, processedPartition,
                                                      threadTempCaches[i]);
                    });
        }

        // wait for complete
        for (const auto &thread: threadPool) {
            if (thread->joinable()) {
                thread->join();
            }
        }
    }

    RFFResult MB2Locator::checkPartitionStatus() const {
        const auto hasStatus = [this](const PartitionStatus target) {
            return std::ranges::find(status, target) != status.end();
        };
        if (state.interruptRequested() || hasStatus(PartitionStatus::INTERRUPTED))
            return RFFResults::CANCELLED;
        if (hasStatus(PartitionStatus::ERROR_Z_ESCAPED))
            return RFFResults::ERROR_STMS_Z_ESCAPED;
        return RFFResults::SUCCESS;
    }

    RFFResult MB2Locator::locate(MB2LocateResult &result) {
        dex dcd = static_cast<complex<dex>>(reference.hnreRows.back().mbNucleusOff).max();
        if (dcd.is_zero())
            return RFFResults::ERROR_STMS_ALREADY_NUCLEUS;

        initRows();
        progress = std::make_unique<MB2LocateProgress>(reference);
        status.resize(threads);
        threadTempCaches.resize(threads);

        history = {.dcExp10 = rff_math::log10_approx(dcd)};
        dex error = dex::ZERO;
        const double logScale = rows.front().logScale;
        double aimLogZoom = rff_math::log10(reference.hnreRows.back().dcTransform.norm());

        do {
            if (!checkAndUpdateHistory(rff_math::log10_approx(dcd), error)) {
                return RFFResults::ERROR_STMS_NUCLEUS_NOT_FOUND;
            }

            const int64_t aimExp10 = Perturbator::logZoomToExp10(aimLogZoom + MB2_LOG_ZOOM_OFFSET);

            prepareApproxAmplitudes();
            progress->startStep();
            solvePartitionsParallel(aimExp10);
            if (const RFFResult r = checkPartitionStatus(); r != RFFResults::SUCCESS)
                return r;

            setExp10(Perturbator::logZoomToExp10(aimLogZoom + MB2_LOG_ZOOM_OFFSET - logScale));
            rows.front().cTranslation.slope = fixed_point_complex(rff_math::exp10(logScale), dex::ZERO, exp10);
            linearizeRows();
            solveDc();
            applyTranslations();

            const auto fpgBn = static_cast<complex<dex>>(rows.back().checkpointTranslations.back().slope);
            const dex mbScale = (rows.back().calcFzgAn() * fpgBn).norm();
            if (mbScale.is_zero()) {
                return RFFResults::ERROR_STMS_ALREADY_NUCLEUS;
            }

            aimLogZoom = rff_math::log10(mbScale);
            dcd = static_cast<complex<dex>>(dc).max();
            error = rff_math::try_normalized_value(dcd * fpgBn.max());
            progress->finishStep(aimLogZoom, dcd.is_zero() ? -aimLogZoom : rff_math::log10(dcd));

        } while (rff_math::log10(dcd) > -aimLogZoom);

        result = {.center = rows.front().c, .logZoom = aimLogZoom - logScale + MB2_LOG_ZOOM_OFFSET};
        return RFFResults::SUCCESS;
    }
} // namespace merutilm::rff2
