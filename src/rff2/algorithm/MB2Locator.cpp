//
// Created by Merutilm on 9/26/26.
// Sensitivity-Tapered Multiple Shooting (STMS) Algorithm by GPT-6 Astra on 2026-09-10
// Re-Implemented by Merutilm on 2026-09-13


#include "MB2Locator.hpp"
#include "../constants/Constants.hpp"
#include "Perturbator.h"
#include "RFFResult.hpp"
#include "ReferenceUtils.hpp"

namespace merutilm::rff2 {

    MB2Locator::MB2Locator(const ParallelRenderState &state, const fixed_point_complex &refCenter,
                           const fixed_point_complex &dcNucleusApprox, std::vector<ReferenceCheckpoint> checkpoints,
                           const FrtReferenceSettings &refSettings, const FrtGeneralSettings &generalSettings,
                           const ExpLocatorSettings &locSettings, FnListeners::FnLocatingMB2W &&fnLocatingMB2W) :
        state(state), refSettings(refSettings), generalSettings(generalSettings), locSettings(locSettings),
        currCenter(refCenter), dcNucleus(dcNucleusApprox), checkpoints(std::move(checkpoints)),
        fnLocatingMB2W(std::move(fnLocatingMB2W)) {

        std::ranges::fill(exp10History, 10);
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
        cache.c = currCenter;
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
                    c = currCenter;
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

        blockResult.fzgAn = an;
        blockResult.fzgAn0 = static_cast<complex<dex>>(an);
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

    void MB2Locator::translateCenter(const fixed_point_complex &t, const fixed_point_complex &u) {
        prevCenter = currCenter;
        fixed_point_complex::add(dcNucleus, t, checkpoints.back().z);
        ReferenceUtils::calcCenterOffset(dcNucleus, dcNucleus, u, threadTempCaches[0].temps);
        // TODO dc transform for HNRE feature

        fixed_point_complex::add(currCenter, currCenter, dcNucleus);
    }

    void MB2Locator::rebaseCheckpoints(const std::vector<fixed_point_complex> &tt,
                                       const std::vector<fixed_point_complex> &ut) {
        for (uint32_t i = 1; i < checkpoints.size(); ++i) {
            auto &checkpoint = checkpoints[i];

            fixed_point_complex::mul(temp, dcNucleus, ut[i], threadTempCaches[0].temps);
            fixed_point_complex::add(checkpoint.z, checkpoint.z, tt[i]);
            fixed_point_complex::add(checkpoint.z, checkpoint.z, temp);
        }
    }

    void MB2Locator::calculateAmplitudes(fixed_point_complex &fzgAn, complex<dex> &fzgAn0, complex<dex> &fpgBn,
                                         std::vector<fixed_point_complex> &tt, std::vector<fixed_point_complex> &ut) {
        fzgAn0 = complex<dex>::ONE;
        fzgAn.one();
        tt[0].zero();
        ut[0].zero();


        for (uint32_t i = 0; i < blockResults.size(); ++i) {
            const auto &blockResult = blockResults[i];
            fzgAn0 = (fzgAn0 * static_cast<complex<dex>>(blockResult.fzgAn)).try_normalized_value();
            fixed_point_complex::mul(fzgAn, fzgAn, blockResult.fzgAn, threadTempCaches[0].temps);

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
            an *= blockResults[i].fzgAn0;
            an = an.try_normalized_value();
        }
    }

    void MB2Locator::reserveExp10(std::vector<fixed_point_complex> &tt, std::vector<fixed_point_complex> &ut,
                                  const int64_t aimExp10) {

        // partition size A
        // maximum value 2^A
        // 2^A => (2^6)^(A/6) => 64^(A/6)
        // can be squared. multiplying 2
        const uint64_t alloc =
                -fixed_point_decimal::exp10_to_exp2div64(aimExp10 - Constants::Fractal::EXP10_ADDITION) * 2 + 1;
        const uint64_t abnAlloc =
                -fixed_point_decimal::exp10_to_exp2div64(aimExp10 - Constants::Fractal::EXP10_ADDITION) * 2 +
                refSettings.partitionSize / 3 + 1;

        currCenter.try_realloc_inc(alloc);
        dcNucleus.try_realloc_inc(alloc);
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
            blockResult.fzgAn.try_realloc_inc(abnAlloc);
            blockResult.residual.try_realloc_inc(abnAlloc);
        }
    }

    void MB2Locator::setFieldExp10(const int64_t exp10) {

        currCenter.set_exp10(exp10);
        dcNucleus.set_exp10(exp10);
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
            blockResult.fzgAn.set_exp10(exp10);
        }
    }

    void MB2Locator::setExp10(fixed_point_complex &fzgAn, std::vector<fixed_point_complex> &tt,
                              std::vector<fixed_point_complex> &ut, const int64_t exp10) {
        fzgAn.set_exp10(exp10);

        for (auto &tt0: tt) {
            tt0.set_exp10(exp10);
        }
        for (auto &ut0: ut) {
            ut0.set_exp10(exp10);
        }
    }

    bool MB2Locator::checkAndUpdateHistory(const int64_t dcCurrExp10) {
        for (uint32_t i = 1; i < static_cast<uint32_t>(exp10History.size()); ++i) {
            exp10History[i - 1] = exp10History[i];
        }
        exp10History.back() = dcCurrExp10;
        if (exp10History.front() - dcCurrExp10 <= 1 || dcCurrExp10 - exp10History[exp10History.size() - 2] > 10) {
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

    void MB2Locator::solvePartitionsParallel(const int64_t aimExp10, const int64_t dcCurrExp10) {


        std::vector<std::unique_ptr<std::jthread>> threadPool(generalSettings.threads);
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
    void MB2Locator::calcLogZoomAndDcScale(const complex<dex> &fzgAn, const complex<dex> &fpgBn, complex<dex> &mbScale,
                                           double &aimLogZoom, int64_t &aimExp10) {
        mbScale = fzgAn * fpgBn;

        if (!mbScale.is_zero()) {
            aimLogZoom = rff_math::log10(mbScale.max());
            aimExp10 = Perturbator::logZoomToExp10(aimLogZoom + MB2_LOG_ZOOM_OFFSET);
        }
    }

    bool MB2Locator::shouldAbort() {
        if (state.interruptRequested()) {
            return true;
        }

        return std::ranges::any_of(status, [](const PartitionStatus &s) { return s != PartitionStatus::SUCCESS; });
    }

    RFFResult MB2Locator::stmsLocateNucleus(const int64_t aimExp10, MB2NucleusInfo *nucleusInfo) && {

        blockResults.resize(checkpoints.size() - 1);

        for (uint32_t i = 0; i < blockResults.size(); i++) {
            blockResults[i].fzgAn0 = checkpoints[i + 1].fzgAn;
        }

        approxAmplitudes.resize(checkpoints.size() - 1);
        status.resize(generalSettings.threads);
        threadTempCaches.resize(generalSettings.threads);

        complex<dex> fzgAn0 = complex<dex>::ONE;
        complex<dex> fpgBn = complex<dex>::ZERO;

        std::vector tt(checkpoints.size(), fixed_point_complex{0.0, 0.0, aimExp10});
        std::vector ut(checkpoints.size(), fixed_point_complex{0.0, 0.0, aimExp10});

        fixed_point_complex fzgAn(aimExp10);
        reserveExp10(tt, ut, aimExp10);
        setFieldExp10(aimExp10);

        dex dcd;
        do {
            dcd = static_cast<complex<dex>>(dcNucleus).max();
            const int64_t dcCurrExp10 = dcd.is_zero() ? aimExp10 : rff_math::log10_approx(dcd);
            if (!checkAndUpdateHistory(dcCurrExp10)) {
                return RFFResult::ERROR_LOCATE_FAILED;
            }

            prepareApproxAmplitudes();
            solvePartitionsParallel(aimExp10, dcCurrExp10);
            if (shouldAbort())
                return RFFResult::TERMINATED;
            setExp10(fzgAn, tt, ut, aimExp10);
            setFieldExp10(aimExp10);
            calculateAmplitudes(fzgAn, fzgAn0, fpgBn, tt, ut);
            translateCenter(tt.back(), ut.back());
            rebaseCheckpoints(tt, ut);
        } while (rff_math::log10(dcd) > aimExp10);

        *nucleusInfo = MB2NucleusInfo{.nucleus = std::move(currCenter), .fzgAn = std::move(fzgAn), .fpgBn = fpgBn};
        return RFFResult::SUCCESS;
    }

    RFFResult MB2Locator::stmsLocate(const dex dcMax, MB2LocateResult *locateResult) && {

        const int64_t refExp10 = Perturbator::logZoomToExp10(generalSettings.logZoom);
        double aimLogZoom = generalSettings.logZoom * 2;
        int64_t aimExp10 = refExp10 * 2;

        // copy highestHNRECheckpoints
        blockResults.resize(checkpoints.size() - 1);
        for (uint32_t i = 0; i < blockResults.size(); i++) {
            blockResults[i].fzgAn0 = checkpoints[i + 1].fzgAn;
        }

        approxAmplitudes.resize(checkpoints.size() - 1);
        status.resize(generalSettings.threads);
        threadTempCaches.resize(generalSettings.threads);

        fixed_point_complex fzgAn{};
        complex<dex> fzgAn0 = complex<dex>::ONE;
        complex<dex> fpgBn = complex<dex>::ZERO;

        std::vector tt(checkpoints.size(), fixed_point_complex{0.0, 0.0, refExp10});
        std::vector ut(checkpoints.size(), fixed_point_complex{0.0, 0.0, refExp10});

        temp.set_exp10(refExp10);
        for (auto &t: threadTempCaches[0].temps) {
            t.set_exp10(refExp10);
        }

        dex dcd = static_cast<complex<dex>>(dcNucleus).max();
        complex<dex> mbScale = complex<dex>::ONE;

        if (dcMax < dcd) {
            vkh::logger::log_err("Center could not be found");
            return RFFResult::ERROR_LOCATE_OUTSIDE_NUCLEUS;
        }
        currCenter.set_exp10(refExp10);
        dcNucleus.set_exp10(refExp10);
        fixed_point_complex::add(currCenter, currCenter, dcNucleus);


        reserveExp10(tt, ut, aimExp10);
        setExp10(fzgAn, tt, ut, aimExp10);
        setFieldExp10(aimExp10);

        do {

            const int64_t dcCurrExp10 = dcd.is_zero() ? aimExp10 : rff_math::log10_approx(dcd);
            if (!checkAndUpdateHistory(dcCurrExp10)) {
                return RFFResult::ERROR_LOCATE_FAILED;
            }

            prepareApproxAmplitudes();
            solvePartitionsParallel(aimExp10, dcCurrExp10);
            if (shouldAbort())
                return RFFResult::TERMINATED;
            setExp10(fzgAn, tt, ut, aimExp10);
            setFieldExp10(aimExp10);
            calculateAmplitudes(fzgAn, fzgAn0, fpgBn, tt, ut);
            translateCenter(tt.back(), ut.back());
            rebaseCheckpoints(tt, ut);
            calcLogZoomAndDcScale(fzgAn0, fpgBn, mbScale, aimLogZoom, aimExp10);
            dcd = static_cast<complex<dex>>(dcNucleus).max();

            if (mbScale.is_zero()) {
                vkh::logger::log_err("minibrot size cannot be measured");
                return RFFResult::ERROR_LOCATE_FAILED;
            }

        } while (rff_math::log10(dcd) > -aimLogZoom);

        const auto resultLogZoom = aimLogZoom + MB2_LOG_ZOOM_OFFSET;

        *locateResult = MB2LocateResult{.center = std::move(currCenter), .logZoom = resultLogZoom};
        return RFFResult::SUCCESS;
    }
} // namespace merutilm::rff2
