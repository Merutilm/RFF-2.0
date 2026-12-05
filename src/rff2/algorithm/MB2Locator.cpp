//
// Created by Merutilm on 9/26/26.
// Sensitivity-Tapered Multiple Shooting (STMS) Algorithm by GPT-6 Astra on 2026-09-10
// Re-Implemented by Merutilm on 2026-09-13


#include "MB2Locator.hpp"

#include "../calc/iteration_types.hpp"

namespace merutilm::rff2 {

    MB2Locator::MB2Locator(const ParallelRenderState &state, const MB2RenderDataBase &data,
                           const ExpLocatorSettings &locSettings, FnListeners::FnLocatingMB2W &&fnLocatingMB2W) :
        state(state), reference(*data.getReference()), locSettings(locSettings),
        threads(data.fractalSettings.general.threads), hnreHighestCenter(data.fractalSettings.reference.center),
        checkpoints(data.getReference()->highestHNRECheckpoints), fnLocatingMB2W(std::move(fnLocatingMB2W)) {

    }


    PartitionStatus MB2Locator::processPartition(const uint32_t partitionIndex, const int64_t dcCurrExp10,
                                                 const int64_t aimExp10, ThreadTempCache &cache) {

        const ReferenceCheckpoint &currentCheckpoint = checkpoints[partitionIndex];
        const ReferenceCheckpoint &nextCheckpoint = checkpoints[partitionIndex + 1];
        auto &blockResult = blockResults[partitionIndex];

        const itt::ref startIteration = currentCheckpoint.refIteration;
        const itt::ref endIteration = nextCheckpoint.refIteration;


        const int64_t cutDigitCount = getCutDigitCount(approxAmplitudes[partitionIndex]);
        const int64_t srcExp10 = aimExp10 / 2;
        const int64_t exp10Decrement = std::max(static_cast<int64_t>(1), srcExp10 - dcCurrExp10);

        // magic number 3 and 64 is experimental, appropriate value is unknown.
        // magic number 4 in latter is double-step behind newton precision.
        const int64_t exp10 = locSettings.burst ? std::max(srcExp10 - exp10Decrement * 3 + cutDigitCount - 64, aimExp10)
                                                : std::max(srcExp10 - exp10Decrement * 4, aimExp10);

        int64_t currentExp10 = exp10;
        cache.z = currentCheckpoint.z;
        cache.zExpected = nextCheckpoint.z;
        cache.c = hnreHighestCenter;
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

            if (iteration > 0) {
                fixed_point_complex::mul(an, an, z, cache.temps);
                fixed_point_complex::dbl(an, an);
            }

            fixed_point_complex::mul(bn, bn, z, cache.temps);
            fixed_point_complex::dbl(bn, bn);
            bn.add_one();

            fixed_point_complex::sqr(z, z, cache.temps);
            fixed_point_complex::add(z, z, c);


            // the code below is currently not working for specific location, i dont know why
            if (locSettings.burst) {

                if (static_cast<complex<dex>>(z).max() > dex(1e8)) {
                    return PartitionStatus::ERROR_BURST_Z_ESCAPED;
                }

                const int64_t cutDigit = getCutDigitCount(static_cast<complex<dex>>(an));
                currentExp10 = std::min(static_cast<int64_t>(-1), exp10 + cutDigit);
                const int64_t exp2div64 = fixed_point_decimal::exp10_to_exp2div64(currentExp10);

                if (exp2div64 != prevExp2div64) {
                    z.set_exp10(currentExp10);
                    c = hnreHighestCenter;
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

        blockResult.fzgAn = static_cast<complex<dex>>(an);
        return PartitionStatus::SUCCESS;
    }

    PartitionStatus MB2Locator::processPartitions(const int64_t dcCurrExp10, const int64_t aimExp10,
                                                  std::mutex &partitionPickerMutex, uint32_t &processedPartition,
                                                  ThreadTempCache &cache) {
        while (true) {
            uint32_t partitionIndex = 0;
            {
                std::scoped_lock lock(partitionPickerMutex);
                partitionIndex = processedPartition++;

                if (partitionIndex >= checkpoints.size() - 1) {
                    return PartitionStatus::SUCCESS;
                }

                fnLocatingMB2W(dcCurrExp10, partitionIndex, static_cast<uint32_t>(checkpoints.size() - 1));
            }

            const PartitionStatus result = processPartition(partitionIndex, dcCurrExp10, aimExp10, cache);

            if (result != PartitionStatus::SUCCESS)
                return result;
        }
    }

    void MB2Locator::translateHNREHighestCenter(fixed_point_complex &dc, const fixed_point_complex &t,
                                     const fixed_point_complex &u) {
        fixed_point_complex::add(temp, t, checkpoints.back().z);
        ReferenceUtils::calcCenterOffset(dc, temp, u, threadTempCaches[0].temps);
        fixed_point_complex::add(hnreHighestCenter, hnreHighestCenter, dc);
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

    void MB2Locator::calculateAmplitudes(complex<dex> &fzgAn, complex<dex> &fpgBn, std::vector<fixed_point_complex> &tt,
                                         std::vector<fixed_point_complex> &ut) {
        fzgAn = complex<dex>::ONE;
        tt[0].zero();
        ut[0].zero();


        for (uint32_t i = 0; i < blockResults.size(); ++i) {
            const auto &blockResult = blockResults[i];
            fzgAn = (fzgAn * blockResult.fzgAn).try_normalized_value();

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
            an *= blockResults[i].fzgAn;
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

        hnreHighestCenter.try_realloc_inc(alloc);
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
        hnreHighestCenter.set_exp10(exp10);
        temp.set_exp10(exp10);


        for (auto &checkpoint: checkpoints) {
            checkpoint.z.set_exp10(exp10);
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

    bool MB2Locator::checkAndUpdateHistory(std::array<int64_t, EXP10_HISTORY_LENGTH> &exp10History,
                                           const int64_t dcCurrExp10, const bool burst) {
        for (uint32_t i = 1; i < static_cast<uint32_t>(exp10History.size()); ++i) {
            exp10History[i - 1] = exp10History[i];
        }
        exp10History.back() = dcCurrExp10;
        if (exp10History.front() - dcCurrExp10 <= 1 || dcCurrExp10 - exp10History[exp10History.size() - 2] > 10) {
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
    void MB2Locator::refreshTargetMBInfos(const complex<dex> &fzgAn, const complex<dex> &fpgBn,
                                          const fixed_point_complex &dc, double &aimLogZoom, int64_t &aimExp10,
                                          dex &dcd) {
        dex mbScale = (fzgAn * fpgBn).norm();

        if (mbScale.is_zero()) {
            aimLogZoom = 0;
            aimExp10 = 0;
            dcd = dex::ZERO;
        } else {
            aimLogZoom = rff_math::log10(mbScale);
            aimExp10 = Perturbator::logZoomToExp10(aimLogZoom + MB2_LOG_ZOOM_OFFSET);
            dcd = static_cast<complex<dex>>(dc).max();
        }
    }

    bool MB2Locator::shouldAbort() {
        if (state.interruptRequested()) {
            return true;
        }

        return std::ranges::any_of(status, [](const PartitionStatus &s) { return s != PartitionStatus::SUCCESS; });
    }

    [[nodiscard]] RFFResult MB2Locator::calculateTransform(HNREFullTransform &transform, fixed_point_complex c,
                                                           int64_t exp10) {
        // TODO STMS parallelize
        fixed_point_complex z(exp10);
        fixed_point_complex fzgAn(exp10);
        fixed_point_complex fpgBn(exp10);
        fixed_point_complex temp(exp10);
        c.set_exp10(exp10);
        setExp10(exp10);

        fixed_point_complex dzTransform(1, 0, exp10);
        fixed_point_complex dcTransform(1, 0, exp10);

        assert(reference.hnreCount() >= 1);

        auto &tTemps = threadTempCaches[0].temps;

        for (size_t i = 0; i < reference.hnreCount() - 1; ++i) {
            z.zero();
            fzgAn.one();
            fpgBn.zero();

            const HNREDataBase &data = reference.hnreData(i);
            const itt::ref longestPeriod = data.longestPeriod();


            for (itt::ref j = 0; j < longestPeriod; ++j) {
                if (j % Constants::Fractal::HOTPATH_INTERRUPT_CHECK_INTERVAL == 0 && state.interruptRequested()) {
                    return RFFResults::CANCELLED;
                }
                if (static_cast<complex<double>>(z).max() > reference.generalSettings.bailout) {
                    return RFFResults::ERROR_STMS_Z_ESCAPED;
                }

                if (j > 0) {
                    fixed_point_complex::mul(fzgAn, z, fzgAn, tTemps);
                    fixed_point_complex::dbl(fzgAn, fzgAn);
                }
                fixed_point_complex::mul(fpgBn, z, fpgBn, tTemps);
                fixed_point_complex::dbl(fpgBn, fpgBn);
                fpgBn.add_one();

                fixed_point_complex::sqr(z, z, tTemps);
                fixed_point_complex::add(z, z, c);
            }

            fixed_point_complex::mul(dzTransform, dzTransform, fzgAn, tTemps);
            fixed_point_complex::mul(temp, fzgAn, fpgBn, tTemps);
            fixed_point_complex::mul(dcTransform, dcTransform, temp, tTemps);
            fixed_point_complex::mul(c, fzgAn, z, tTemps);
        }

        transform = {.dzTransform = std::move(dzTransform),
                     .dcTransform = std::move(dcTransform),
                     .hnreHighestC = std::move(c)};
        return RFFResults::SUCCESS;
    }

    RFFResult MB2Locator::applyTransformCorrection(const int64_t aimExp10, double &lastHNRELogMBScale, fixed_point_complex &dc) {
        assert(reference.hnreCount() >= 1);
        if (reference.hnreCount() == 1) {
            currActualCenter = hnreHighestCenter;
            return RFFResults::SUCCESS;
        }
        //expand precision
        const int64_t mbScaleExp10 = static_cast<int64_t>(lastHNRELogMBScale);
        setExp10(aimExp10 + mbScaleExp10);
        dc.set_exp10(aimExp10 + mbScaleExp10);
        currActualCenter.set_exp10(aimExp10 + mbScaleExp10);

        if (RFFResult r; (r = calculateTransform(currTransform, currActualCenter, aimExp10 + mbScaleExp10)) != RFFResults::SUCCESS) {
            return r;
        }

        fixed_point_complex::sub(dc, hnreHighestCenter, currTransform.hnreHighestC);
        fixed_point_complex::div(temp, dc, currTransform.dcTransform, threadTempCaches[0].temps);
        fixed_point_complex::add(currActualCenter, currActualCenter, temp);

        hnreHighestCenter = currTransform.hnreHighestC;
        lastHNRELogMBScale = -rff_math::log10(static_cast<complex<dex>>(currTransform.dcTransform).norm());

        //recover precision
        dc.set_exp10(aimExp10);
        setExp10(aimExp10);

        return RFFResults::SUCCESS;
    }
    RFFResult MB2Locator::locate(MB2LocateResult &result) {

        const int64_t refExp10 = Perturbator::logZoomToExp10(reference.generalSettings.logZoom);
        double aimLogZoom = reference.generalSettings.logZoom * 2;
        int64_t aimExp10 = refExp10 * 2;

        // copy highestHNRECheckpoints
        blockResults.resize(checkpoints.size() - 1, BlockResult{
                                                            .residual = fixed_point_complex(0.0, 0.0, refExp10),
                                                            .fzgAn = complex<dex>::ONE,
                                                    });

        for (uint32_t i = 0; i < blockResults.size(); i++) {
            blockResults[i].fzgAn = checkpoints[i + 1].fzgAn;
        }

        approxAmplitudes.resize(checkpoints.size() - 1);
        status.resize(threads);
        threadTempCaches.resize(threads);

        complex<dex> fzgAn = complex<dex>::ONE;
        complex<dex> fpgBn = complex<dex>::ZERO;

        std::vector tt(checkpoints.size(), fixed_point_complex{0.0, 0.0, refExp10});
        std::vector ut(checkpoints.size(), fixed_point_complex{0.0, 0.0, refExp10});

        temp.set_exp10(refExp10);
        for (auto &t: threadTempCaches[0].temps) {
            t.set_exp10(refExp10);
        }

        fixed_point_complex dc = reference.hnreHighestData().mbNucleusOff;
        dc.set_exp10(refExp10);
        dex dcd = static_cast<complex<dex>>(dc).max();

        std::array<int64_t, EXP10_HISTORY_LENGTH> exp10History{};
        std::ranges::fill(exp10History, 10);

        if (reference.hnreCount() == 1 && reference.dcMax < dcd) {
            return RFFResults::ERROR_STMS_OUTSIDE_NUCLEUS;
        }


        hnreHighestCenter = reference.hnreHighestData().mbNucleus;
        hnreHighestCenter.set_exp10(refExp10);
        currActualCenter = reference.c;

        reserveExp10(dc, tt, ut, aimExp10);

        double lastHNRELogMBScale = reference.hnreCount() == 1 ? 0 : refExp10;

        do {

            const int64_t dcCurrExp10 = dcd.is_zero() ? aimExp10 : rff_math::log10_approx(dcd);
            if (!checkAndUpdateHistory(exp10History, dcCurrExp10, locSettings.burst)) {
                return RFFResults::ERROR_STMS_NUCLEUS_NOT_FOUND;
            }

            prepareApproxAmplitudes();
            solvePartitionsParallel(aimExp10, dcCurrExp10);
            if (shouldAbort())
                return RFFResults::CANCELLED;
            setExp10(dc, tt, ut, aimExp10);
            calculateAmplitudes(fzgAn, fpgBn, tt, ut);
            translateHNREHighestCenter(dc, tt.back(), ut.back());

            RFFResult r;
            if ((r = applyTransformCorrection(aimExp10, lastHNRELogMBScale, dc)) != RFFResults::SUCCESS)
                return r;
            rebaseCheckpoints(dc, tt, ut);
            refreshTargetMBInfos(fzgAn, fpgBn, dc, aimLogZoom, aimExp10, dcd);

            if (dcd.is_zero()) {
                return RFFResults::ERROR_STMS_SIZE_MEASURE_FAILED;
            }

        } while (rff_math::log10(dcd) > -aimLogZoom);

        const auto resultLogZoom = aimLogZoom - lastHNRELogMBScale + MB2_LOG_ZOOM_OFFSET;

        result = MB2LocateResult{.center = std::move(currActualCenter), .logZoom = resultLogZoom};
        return RFFResults::SUCCESS;
    }
} // namespace merutilm::rff2
