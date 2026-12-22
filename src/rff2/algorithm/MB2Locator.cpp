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
        const double logZoom = reference.generalSettings.logZoom;
        for (const HNRERowData &data: reference.hnreRows) {
            LocateRow &row = rows.emplace_back(LocateRow{
                    .c = data.inputC,
                    .fzgAn = data.fzgAn,
                    .fzgAnDerivative = data.fzgAnDerivative,
                    .dcTransform = data.dcTransform,
                    .checkpoints = {},
                    .checkpointLevels = {},
                    .aimLogZoom = logZoom * 2,
                    .aimExp10 = Perturbator::logZoomToExp10(logZoom) * 2,
            });
            for (size_t i = 0; i < data.segmentCount; ++i) {
                const HNREDataBase &segment = reference.segmentData(data.firstSegment + i);
                row.checkpoints.insert(row.checkpoints.end(), segment.checkpoints.begin(), segment.checkpoints.end());
                row.checkpointLevels.resize(row.checkpoints.size(), segment.level);
            }
            // the last z must be in the coordinate of the row, solveLevelTransforms() will fill the difference
            if (row.checkpointLevels.back() != rows.size() - 1) {
                row.checkpoints.emplace_back(fixed_point_complex(0.0, 0.0, -1), 0, complex<dex>::ONE);
                row.checkpointLevels.push_back(rows.size() - 1);
            }
        }
    }

    void MB2Locator::prepareLowerLevels(const size_t rowIndex) {
        currentRow = rowIndex;
        lowerCenters.clear();
        lowerFzgAns.clear();
        lowerScales.assign(rowIndex, complex<dex>::ONE);
        if (std::ranges::min(checkpointLevels) == rowIndex)
            return; // the row does not depend on the lower levels

        complex<dex> scale = complex<dex>::ONE;
        for (size_t i = rowIndex; i > 0; --i) {
            scale = (scale / rows[i - 1].dcTransform).try_normalized_value();
            lowerScales[i - 1] = scale;
        }
        for (size_t i = 0; i < rowIndex; ++i) {
            lowerCenters.push_back(rows[i].c);
            lowerFzgAns.push_back(rows[i].fzgAn);
        }
    }

    void MB2Locator::translateLowerLevels(const fixed_point_complex &dc, const int64_t aimExp10) {
        auto &temps = threadTempCaches[0].temps;
        for (size_t i = 0; i < lowerCenters.size(); ++i) {
            const complex<dex> &scale = lowerScales[i];
            const complex<dex> fzgAnScale = (scale * rows[i].fzgAnDerivative).try_normalized_value();

            fixed_point_complex::mul(temp, dc, fixed_point_complex(scale, aimExp10), temps);
            fixed_point_complex::add(lowerCenters[i], lowerCenters[i], temp);

            fixed_point_complex::mul(temp, dc, fixed_point_complex(fzgAnScale, aimExp10), temps);
            fixed_point_complex::mul(temp, temp, lowerFzgAns[i], temps);
            fixed_point_complex::add(lowerFzgAns[i], lowerFzgAns[i], temp);
        }
    }

    void MB2Locator::solveLevelTransforms(const int64_t aimExp10) {
        if (lowerCenters.empty())
            return;

        setExp10(aimExp10);
        auto &temps = threadTempCaches[0].temps;
        for (uint32_t i = 0; i < blockResults.size(); ++i) {
            if (isLevelTransform(i)) {
                auto &[residual, an, bn] = blockResults[i];
                const size_t start = checkpointLevels[i];
                const size_t end = checkpointLevels[i + 1];
                complex<dex> derivative = complex<dex>::ZERO;

                fixed_point_complex transform(complex<dex>::ONE, aimExp10);
                for (size_t j = std::min(start, end); j < std::max(start, end); ++j) {
                    fixed_point_complex::mul(transform, transform, lowerFzgAns[j], temps);
                    derivative = (derivative + rows[j].fzgAnDerivative * lowerScales[j]).try_normalized_value();
                }
                if (start > end) {
                    fixed_point_complex::div(transform, fixed_point_complex(complex<dex>::ONE, aimExp10), transform, temps);
                    derivative = -derivative;
                }
                an = transform;

                // the transform is also changed by dc
                fixed_point_complex::mul(residual, checkpoints[i].z, transform, temps);
                fixed_point_complex::mul(bn, residual, fixed_point_complex(derivative, aimExp10), temps);
                fixed_point_complex::sub(residual, residual, checkpoints[i + 1].z);
            }
        }
    }


    int64_t MB2Locator::calcPartitionExp10(const int64_t dcCurrExp10, const int64_t aimExp10,
                                           const int64_t cutDigitCount) const {
        const int64_t srcExp10 = aimExp10 / 2;
        const int64_t exp10Decrement = std::max(static_cast<int64_t>(1), srcExp10 - dcCurrExp10);

        // magic number 3 and 64 is experimental, appropriate value is unknown.
        // magic number 4 in latter is double-step behind newton precision.
        return locSettings.burst ? std::max(srcExp10 - exp10Decrement * 3 + cutDigitCount - 64, aimExp10)
                                 : std::max(srcExp10 - exp10Decrement * 4, aimExp10);
    }

    PartitionStatus MB2Locator::processPartition(const uint32_t partitionIndex, const int64_t dcCurrExp10,
                                                 const int64_t aimExp10, ThreadTempCache &cache) {

        const ReferenceCheckpoint &currentCheckpoint = checkpoints[partitionIndex];
        const ReferenceCheckpoint &nextCheckpoint = checkpoints[partitionIndex + 1];
        auto &blockResult = blockResults[partitionIndex];

        const itt::ref startIteration = currentCheckpoint.refIteration;
        const itt::ref endIteration = nextCheckpoint.refIteration;


        const int64_t cutDigitCount = getCutDigitCount(approxAmplitudes[partitionIndex]);
        const int64_t exp10 = calcPartitionExp10(dcCurrExp10, aimExp10, cutDigitCount);
        // After the escape, the number of digits is doubled at every iteration.
        // It must be stopped before the integer part becomes longer than the decimal part.
        const dex escapeRadius = locSettings.burst ? dex(1e8) : rff_math::exp10(-static_cast<double>(exp10));

        int64_t currentExp10 = exp10;
        cache.z = currentCheckpoint.z;
        cache.zExpected = nextCheckpoint.z;
        const fixed_point_complex &center = levelCenter(checkpointLevels[partitionIndex]);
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
        an.set_exp10(currentExp10);
        bn.set_exp10(currentExp10);

        int64_t prevExp2div64 = 0;

        // An, Bn generation
        for (itt::ref iteration = startIteration; iteration < endIteration; ++iteration) {

            if (iteration % Constants::Fractal::HOTPATH_INTERRUPT_CHECK_INTERVAL && state.interruptRequested())
                return PartitionStatus::INTERRUPTED;

            // z is zero only at the start of the row
            if (iteration > 0 || partitionIndex > 0) {
                fixed_point_complex::mul(an, an, z, cache.temps);
                fixed_point_complex::dbl(an, an);
            }

            fixed_point_complex::mul(bn, bn, z, cache.temps);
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
                currentExp10 = std::min(static_cast<int64_t>(-1), exp10 + cutDigit);
                const int64_t exp2div64 = fixed_point_decimal::exp10_to_exp2div64(currentExp10);

                if (exp2div64 != prevExp2div64) {
                    z.set_exp10(currentExp10);
                    c = center;
                    c.set_exp10(currentExp10);
                    for (auto &t: cache.temps) {
                        t.set_exp10(currentExp10, false);
                    }
                    an.set_exp10(currentExp10);
                    bn.set_exp10(currentExp10);
                    prevExp2div64 = exp2div64;
                }
            }
        }


        zExpected.set_exp10(currentExp10);
        blockResult.residual.set_exp10(currentExp10);
        fixed_point_complex::sub(blockResult.residual, z, zExpected);
        return PartitionStatus::SUCCESS;
    }

    PartitionStatus MB2Locator::processPartitions(const int64_t dcCurrExp10, const int64_t aimExp10,
                                                  std::mutex &partitionPickerMutex, uint32_t &processedPartition,
                                                  ThreadTempCache &cache) {
        while (true) {
            uint32_t blockIndex = 0;
            {
                std::scoped_lock lock(partitionPickerMutex);
                const uint32_t partitionIndex = processedPartition++;

                if (partitionIndex >= partitionBlocks.size()) {
                    return PartitionStatus::SUCCESS;
                }

                blockIndex = partitionBlocks[partitionIndex];
                fnLocatingMB2W(progress->update(partitionIndex, static_cast<uint32_t>(partitionBlocks.size())));
            }

            const PartitionStatus result = processPartition(blockIndex, dcCurrExp10, aimExp10, cache);

            if (result != PartitionStatus::SUCCESS)
                return result;
        }
    }

    void MB2Locator::hnreTranslateToAim(const fixed_point_complex &fzgAn, fixed_point_complex &dc,
                                        const fixed_point_complex &t, const fixed_point_complex &u) {
        temp.zero();
        if (!aimZEnd.is_zero())
            fixed_point_complex::div(temp, aimZEnd, fzgAn, threadTempCaches[0].temps);
        fixed_point_complex::sub(temp, temp, checkpoints.back().z);
        fixed_point_complex::sub(temp, temp, t);
        fixed_point_complex::div(dc, temp, u, threadTempCaches[0].temps);
        fixed_point_complex::add(hnreCurrentCenter, hnreCurrentCenter, dc);
    }

    void MB2Locator::rebaseCheckpoints(const fixed_point_complex &dc, const std::vector<fixed_point_complex> &tt,
                                       const std::vector<fixed_point_complex> &ut) {
        for (uint32_t i = 1; i < checkpoints.size(); ++i) {
            auto &checkpoint = checkpoints[i];

            fixed_point_complex::mul(temp, dc, ut[i], threadTempCaches[0].temps);
            fixed_point_complex::add(checkpoint.z, checkpoint.z, tt[i]);
            fixed_point_complex::add(checkpoint.z, checkpoint.z, temp);
        }
    }

    void MB2Locator::calculateAmplitudes(fixed_point_complex &fzgAn, complex<dex> &fzgAn0, complex<dex> &fpgBn,
                                         std::vector<fixed_point_complex> &tt, std::vector<fixed_point_complex> &ut,
                                         const int64_t aimExp10) {
        fzgAn.one();
        fzgAn0 = complex<dex>::ONE;
        tt[0].zero();
        ut[0].zero();


        for (uint32_t i = 0; i < blockResults.size(); ++i) {
            auto &blockResult = blockResults[i];
            if (const size_t level = checkpointLevels[i]; level != currentRow && !isLevelTransform(i)) {
                // dz/dc of the lower level -> dz/dc of the current row
                fixed_point_complex::mul(blockResult.bn, blockResult.bn, fixed_point_complex(lowerScales[level], aimExp10),
                                         threadTempCaches[0].temps);
            }
            fzgAn0 = (fzgAn0 * static_cast<complex<dex>>(blockResult.an)).try_normalized_value();
            fixed_point_complex::mul(fzgAn, fzgAn, blockResult.an, threadTempCaches[0].temps);

            fixed_point_complex::mul(tt[i + 1], tt[i], blockResult.an, threadTempCaches[0].temps);
            fixed_point_complex::add(tt[i + 1], tt[i + 1], blockResult.residual);

            fixed_point_complex::mul(ut[i + 1], ut[i], blockResult.an, threadTempCaches[0].temps);
            fixed_point_complex::add(ut[i + 1], ut[i + 1], blockResult.bn);
        }
        fpgBn = static_cast<complex<dex>>(ut.back());
    }

    int64_t MB2Locator::getCutDigitCount(const complex<dex> &an) { return rff_math::log10_approx(an.max()); }
    void MB2Locator::prepareApproxAmplitudes() {

        complex<dex> an = complex<dex>::ONE;
        for (uint32_t i = 0; i < static_cast<uint32_t>(blockResults.size()); ++i) {
            approxAmplitudes[i] = an;
            an *= static_cast<complex<dex>>(blockResults[i].an);
            an = an.try_normalized_value();
        }
    }

    void MB2Locator::reserveExp10(fixed_point_complex &dc, std::vector<fixed_point_complex> &tt,
                                  std::vector<fixed_point_complex> &ut, const int64_t aimExp10) {

        // partition size A
        // maximum value 2^A
        // 2^A => (2^6)^(A/6) => 64^(A/6)
        // can be squared. multiplying 2
        const uint64_t alloc =
                -fixed_point_decimal::exp10_to_exp2div64(aimExp10 - Constants::Fractal::EXP10_ADDITION) * 2 + 1;
        const uint64_t abnAlloc =
                -fixed_point_decimal::exp10_to_exp2div64(aimExp10 - Constants::Fractal::EXP10_ADDITION) * 2 +
                reference.refSettings.partitionSize / 3 + 1;

        hnreCurrentCenter.try_realloc_inc(alloc);
        dc.try_realloc_inc(alloc);
        temp.try_realloc_inc(alloc);

        for (auto &tt0: tt) {
            tt0.try_realloc_inc(alloc);
        }
        for (auto &ut0: ut) {
            ut0.try_realloc_inc(alloc);
        }
        for (auto &checkpoint: checkpoints) {
            checkpoint.z.try_realloc_inc(alloc);
        }
        for (auto &threadTempCache: threadTempCaches) {
            threadTempCache.z.try_realloc_inc(alloc);
            threadTempCache.zExpected.try_realloc_inc(alloc);
            threadTempCache.c.try_realloc_inc(alloc);
            for (auto &t: threadTempCache.temps) {
                t.try_realloc_inc(abnAlloc);
            }
        }
        for (auto &blockResult: blockResults) {
            blockResult.an.try_realloc_inc(abnAlloc);
            blockResult.bn.try_realloc_inc(abnAlloc);
            blockResult.residual.try_realloc_inc(abnAlloc);
        }
    }

    void MB2Locator::setExp10(const int64_t exp10) {
        hnreCurrentCenter.set_exp10(exp10);
        fzgAn.set_exp10(exp10);
        temp.set_exp10(exp10);
        aimZEnd.set_exp10(exp10);


        for (auto &checkpoint: checkpoints) {
            checkpoint.z.set_exp10(exp10);
        }
        for (auto &center: lowerCenters) {
            center.set_exp10(exp10);
        }
        for (auto &lowerFzgAn: lowerFzgAns) {
            lowerFzgAn.set_exp10(exp10);
        }
        for (auto &threadTempCache: threadTempCaches) {
            threadTempCache.z.set_exp10(exp10);
            threadTempCache.zExpected.set_exp10(exp10);
            threadTempCache.c.set_exp10(exp10);
            for (auto &t: threadTempCache.temps) {
                t.set_exp10(exp10);
            }
        }
        for (auto &blockResult: blockResults) {
            blockResult.an.set_exp10(exp10);
            blockResult.bn.set_exp10(exp10);
            blockResult.residual.set_exp10(exp10);
        }
    }

    void MB2Locator::setExp10(fixed_point_complex &dc, std::vector<fixed_point_complex> &tt,
                              std::vector<fixed_point_complex> &ut, const int64_t exp10) {
        dc.set_exp10(exp10);
        for (auto &tt0: tt) {
            tt0.set_exp10(exp10);
        }
        for (auto &ut0: ut) {
            ut0.set_exp10(exp10);
        }

        setExp10(exp10);
    }

    bool MB2Locator::checkAndUpdateHistory(LocateHistory &history, const int64_t dcCurrExp10, const dex error,
                                           const bool burst) {
        const int64_t prevExp10 = history.dcExp10;
        history.dcExp10 = dcCurrExp10;

        // The distance is not a proper criterion, because it is almost constant if the nucleus is too far.
        // The error decreases by 1/e at every step in that case, but it can be increased temporarily near the nucleus.
        if (history.minError.is_zero() || error * dex(2) < history.minError) {
            history.minError = error;
            history.stagnantSteps = 0;
        } else {
            ++history.stagnantSteps;
        }
        if (history.stagnantSteps >= MAX_STAGNANT_STEPS || dcCurrExp10 - prevExp10 > 10) {
            if (burst) {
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

    void MB2Locator::solvePartitionsParallel(const int64_t aimExp10, const int64_t dcCurrExp10) {


        std::vector<std::unique_ptr<std::jthread>> threadPool(threads);
        // ReSharper disable once CppTooWideScope
        std::mutex partitionPickerMutex;
        // ReSharper disable once CppTooWideScope
        uint32_t processedPartition = 0;


        for (uint32_t i = 0; i < threadPool.size(); ++i) {
            threadPool[i] = std::make_unique<std::jthread>(
                    [this, dcCurrExp10, aimExp10, &partitionPickerMutex, &processedPartition, i] {
                        status[i] = processPartitions(dcCurrExp10, aimExp10, partitionPickerMutex, processedPartition,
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
        initRows();
        // the solution of the higher row depends on the lower rows if the level goes down
        const bool dependsOnLowerRow =
                std::ranges::any_of(reference.hnreRows, [](const HNRERowData &row) { return row.segmentCount > 1; });
        progress = std::make_unique<MB2LocateProgress>(reference, dependsOnLowerRow);
        double logMBScaleSum = 0;
        MB2LocateStep step;
        bool converged = false;

        for (uint32_t pass = 0; pass < MAX_ROW_PASSES && !converged; ++pass) {
            const fixed_point_complex prevCenter = rows.front().c;
            aimZEnd.zero();
            logMBScaleSum = 0;
            for (size_t i = rows.size(); i > 0; --i) {
                if (RFFResult r; (r = locateRow(i - 1, logMBScaleSum, step)) != RFFResults::SUCCESS) {
                    return r;
                }
                aimZEnd = hnreCurrentCenter;
                logMBScaleSum += step.logMBScale;
            }

            if (dependsOnLowerRow) {
                const int64_t exp10 = Perturbator::logZoomToExp10(logMBScaleSum);
                fixed_point_complex shift = rows.front().c.create_variant(exp10);
                fixed_point_complex::sub(shift, shift, prevCenter.create_variant(exp10));
                const dex shiftMax = static_cast<complex<dex>>(shift).max();
                converged = shiftMax.is_zero() || rff_math::log10(shiftMax) < -logMBScaleSum;
            } else {
                converged = true;
            }
        }
        if (!converged)
            return RFFResults::ERROR_STMS_NUCLEUS_NOT_FOUND;

        result = {
            .center = hnreCurrentCenter,
            .logZoom = logMBScaleSum + MB2_LOG_ZOOM_OFFSET
        };
        return RFFResults::SUCCESS;
    }

    RFFResult MB2Locator::locateRow(const size_t rowIndex, const double logMBScaleSum, MB2LocateStep &result) {
        LocateRow &row = rows[rowIndex];
        checkpoints = row.checkpoints;
        checkpointLevels = row.checkpointLevels;
        prepareLowerLevels(rowIndex);

        // the lower levels require more digits because their dc is smaller
        const complex<dex> minScale =
                lowerCenters.empty() ? complex<dex>::ONE : lowerScales[std::ranges::min(checkpointLevels)];
        const int64_t refExp10 = Perturbator::logZoomToExp10(reference.generalSettings.logZoom);
        double aimLogZoom = row.aimLogZoom;
        const int64_t additionalExp10 =
                -static_cast<int64_t>(logMBScaleSum) + static_cast<int64_t>(rff_math::log10(minScale.max()));
        int64_t aimExp10 = row.aimExp10 + additionalExp10;
        blockResults.resize(checkpoints.size() - 1, BlockResult{
                                                            .residual = fixed_point_complex(0.0, 0.0, refExp10),
                                                    });

        approxAmplitudes.resize(checkpoints.size() - 1);
        status.resize(threads);
        threadTempCaches.resize(threads);

        partitionBlocks.clear();
        for (uint32_t i = 0; i < blockResults.size(); ++i) {
            if (!isLevelTransform(i))
                partitionBlocks.push_back(i);
        }

        complex<dex> fzgAn0 = complex<dex>::ONE;
        complex<dex> fpgBn0 = complex<dex>::ZERO;

        std::vector tt(checkpoints.size(), fixed_point_complex{0.0, 0.0, refExp10});
        std::vector ut(checkpoints.size(), fixed_point_complex{0.0, 0.0, refExp10});


        LocateHistory history;
        dex error = dex::ZERO;

        fixed_point_complex dc = {};
        dex dcd = static_cast<complex<dex>>(reference.hnreRows[rowIndex].mbNucleusOff).max();
        if (dcd.is_zero()) {
            return RFFResults::ERROR_STMS_ALREADY_NUCLEUS;
        }

        dex mbScale;

        hnreCurrentCenter = row.c;
        progress->startRow(rowIndex);

        for (uint32_t i = 0; i < blockResults.size(); i++) {
            blockResults[i].an = fixed_point_complex(checkpoints[i + 1].fzgAn, aimExp10);
        }

        reserveExp10(dc, tt, ut, aimExp10);
        setExp10(dc, tt, ut, aimExp10);
        do {

            const int64_t dcCurrExp10 = rff_math::log10_approx(dcd) + additionalExp10;
            if (!checkAndUpdateHistory(history, dcCurrExp10, error, locSettings.burst)) {
                return RFFResults::ERROR_STMS_NUCLEUS_NOT_FOUND;
            }

            solveLevelTransforms(aimExp10);
            prepareApproxAmplitudes();
            progress->startStep();
            solvePartitionsParallel(aimExp10, dcCurrExp10);
            if (const RFFResult r = checkPartitionStatus(); r != RFFResults::SUCCESS)
                return r;
            setExp10(dc, tt, ut, aimExp10);
            calculateAmplitudes(fzgAn, fzgAn0, fpgBn0, tt, ut, aimExp10);
            hnreTranslateToAim(fzgAn, dc, tt.back(), ut.back());

            rebaseCheckpoints(dc, tt, ut);
            translateLowerLevels(dc, aimExp10);

            mbScale = (fzgAn0 * fpgBn0).norm();
            if (mbScale.is_zero()) {
                return RFFResults::ERROR_STMS_ALREADY_NUCLEUS;
            }

            assert(!mbScale.is_zero());
            aimLogZoom = rff_math::log10(mbScale);
            dcd = static_cast<complex<dex>>(dc).max();
            error = rff_math::try_normalized_value(dcd * fpgBn0.max());
            aimExp10 = Perturbator::logZoomToExp10(aimLogZoom + MB2_LOG_ZOOM_OFFSET) + additionalExp10;
            progress->finishStep(aimLogZoom, dcd.is_zero() ? -aimLogZoom : rff_math::log10(dcd) + logMBScaleSum);

        } while (rff_math::log10(dcd) > -(aimLogZoom + logMBScaleSum));

        row.c = hnreCurrentCenter;
        row.fzgAn = fzgAn;
        row.dcTransform = (fzgAn0 * fpgBn0 + static_cast<complex<dex>>(aimZEnd) * row.fzgAnDerivative).try_normalized_value();
        row.checkpoints = std::move(checkpoints);
        row.aimLogZoom = aimLogZoom;
        row.aimExp10 = aimExp10 - additionalExp10;

        result = MB2LocateStep{.logMBScale = rff_math::log10(mbScale)};
        return RFFResults::SUCCESS;
    }
} // namespace merutilm::rff2
