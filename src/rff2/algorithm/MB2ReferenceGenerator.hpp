//
// Created by Merutilm on 11/8/26.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include "../app/FnListeners.hpp"
#include "../calc/templates.hpp"
#include "../constants/FractalConstants.hpp"
#include "../data/ReferenceData.hpp"
#include "../parallel/ParallelRenderState.h"
#include "../settings/FrtGeneralSettings.hpp"
#include "../settings/FrtHNRESettings.hpp"
#include "../settings/FrtReferenceSettings.hpp"
#include "ComplexApproximator.hpp"
#include "RFFResult.hpp"
#include "ReferenceCheckpoint.hpp"
#include <optional>
#include <srpc-module/Processor.hpp>

namespace merutilm::rff2 {


    enum class SpecialCenterType {
        NONE,
        /**
         * -2 + 0i
         */
        M2,
        /**
         * 0 +- 1i
         */
        PM1I
    };

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    class MB2ReferenceGenerator {

        // input value
        const ParallelRenderState &state;
        const FrtGeneralSettings &generalSettings;
        const FrtReferenceSettings &refSettings;
        fixed_point_complex cTrans;
        fixed_point_complex cOrig;
        const int32_t exp10;
        const size_t highestHNRERefInitialCapacity;
        const dex dcMax;

        // if the requests are empty: no HNRE, using full orbit calculation
        std::vector<HNREReferenceData<Num>> hnreList;
        std::vector<HNRERowData> hnreRows;
        HNREPeriodMat hnrePeriodRequests;
        HNREPeriodMat periodMat;
        const dex interferenceTolerance;
        const bool levelCanGoDown;

        FnRefCalc fnRefCalc;
        Num refSyncRadius2 = Num(pow(10.0, -refSettings.sync.referenceSynchronizationRadiusPower * 2));


        // processing value
        std::unique_ptr<op_thread_pool> sqrTp =
                refSettings.useParallelRefCalculation ? std::make_unique<op_thread_pool>() : nullptr;
        itt::ref refIteration = 0;
        std::array<fixed_point_decimal, fixed_point_util::TEMPS_COUNT> temps{};
        std::vector<ReferenceCheckpoint> checkpoints{};
        fixed_point_complex z = fixed_point_complex(0, 0, exp10);
        fixed_point_complex c;
        complex<Num> z0;
        complex<Num> c0;

        complex<dex> w4;

        complex<Num> fzgAn = complex<Num>::ONE;
        complex<Num> fpgBn = complex<Num>::ZERO;
        fixed_point_complex fzgAnArb;

        complex<Num> fzgAnPartition = complex<Num>::ONE;
        dex dcMaxAdjusted = dcMax;
        int32_t prevExp2div64 = 0;
        SpecialCenterType specialCenterType = SpecialCenterType::NONE;
        std::optional<SRPC::Processor<itt::ref, complex<Num>, ComplexApproximator<Num>>> processor;
        Num minZRadius = Num(1);

        // current level, index of the current row is same as hnreRows.size()
        size_t level = 0;
        bool rowStarted = false;
        Num levelUpRadius2 = Num(0); // z is close enough to the origin to use the higher level if |z|^2 is smaller than this
        std::vector<itt::ref> rowPeriod;
        std::vector<itt::ref> fpgSkipTarget; // if empty: the level has never gone down because of the FPG
        dex segmentStartIteration = dex::ZERO;

        dex maxAnDivZ = dex::ZERO;
        dex maxAnDivZ2 = dex::ZERO; // in the coordinate of the row
        dex maxLevelDzNormMultiplier = dex::ONE; // |z of the max level| / |z of the current level|
        dex maxFpgRatio = dex::ZERO;

        Num radius2;
        std::vector<itt::ref> periodArray = std::vector<itt::ref>();

        // result
        std::unique_ptr<ReferenceData<Num>> result;

    public:
        explicit MB2ReferenceGenerator(const ParallelRenderState &state, const FrtGeneralSettings &generalSettings,
                                       const FrtReferenceSettings &refSettings, int32_t exp10,
                                       size_t highestHNRERefInitialCapacity, dex dcMax,
                                       const FrtHNRESettings &hnreSettings, FnRefCalc &&fnRefCalc);


        RFFResult generate();

        std::unique_ptr<ReferenceData<Num>> extract() &&;

    private:
        [[nodiscard]] RFFResult generateRows();

        /**
         * Whether the last captured period is not repeated, and the view is much larger than the captured Minibrot. It
         * has no advantage, and the image is distorted.
         */
        [[nodiscard]] bool isLastCaptureTooDeep() const;

        /** Generates the last captured row again as the highest row. The other rows are not changed. */
        [[nodiscard]] RFFResult regenerateWithoutLastCapture();

        [[nodiscard]] RFFResult generateRow(std::span<const itt::ref> request, size_t initialCapacity);

        [[nodiscard]] RFFResult processRow(std::span<const itt::ref> request, size_t initialCapacity,
                                           bool detectFpgSkip);

        void initRow();

        void finishRow();

        void openSegment(size_t initialCapacity);

        void closeSegment();

        [[nodiscard]] bool prepareStep(std::span<const itt::ref> request, bool detectFpgSkip);

        void resolveLevel(std::span<const itt::ref> request, bool detectFpgSkip);

        [[nodiscard]] bool canStep(size_t targetLevel, std::span<const itt::ref> request, bool detectFpgSkip);

        void recordFpgSkip(size_t targetLevel);

        void levelDown();

        void levelUp();

        void loadLevel();

        void countStep();

        [[nodiscard]] dex stepPeriod() const { return level == 0 ? dex::ONE : hnreRows[level - 1].mergedPeriod; }

        [[nodiscard]] const fixed_point_complex &levelCenter() const {
            return level == hnreRows.size() ? cTrans : hnreRows[level].inputC;
        }

        [[nodiscard]] dex levelDcMax() const {
            return level == hnreRows.size() ? dcMaxAdjusted : hnreRows[level].dcMaxAdjusted;
        }

        [[nodiscard]] bool isEscaped() const {
            // z of the higher levels returns to the lower level instead of escaping
            return radius2 >= Num(generalSettings.bailout * generalSettings.bailout) &&
                   (level == 0 || interferenceTolerance.is_zero());
        }

        void resetAnBn();

        bool tryUpdateDerivatives(bool detectFpg);

        void updateRowProperties(const complex<dex> &fzgAnDivZ, dex fpgRadius);

        void syncReference();

        [[nodiscard]] int32_t calcCurrentExp10() const {
            return std::min(-1, exp10 + static_cast<int>(rff_math::log10_approx(fzgAn.max())));
        }

        void setPrecision(int32_t currentExp10);

        void updatePrecision();

        void tryAppendPeriodCandidate();

        SpecialCenterType resolveSpecialCenterType() const;

        void applyFormula();

        void stepOnceOptimal();

        void resetPartitionAn() { fzgAnPartition = complex<Num>::ONE; }

        void tryOverwriteApproximatedDerivatives() {
            if (hnrePeriodRequests.levels() > 0)
                return;
            fzgAnArb = fixed_point_complex(fzgAn.re, fzgAn.im, exp10);
        }
    };
    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    MB2ReferenceGenerator<Num, FnRefCalc>::MB2ReferenceGenerator(
            const ParallelRenderState &state, const FrtGeneralSettings &generalSettings,
            const FrtReferenceSettings &refSettings, const int32_t exp10, const size_t highestHNRERefInitialCapacity,
            const dex dcMax, const FrtHNRESettings &hnreSettings, FnRefCalc &&fnRefCalc) :
        state(state), generalSettings(generalSettings), refSettings(refSettings), exp10(exp10),
        highestHNRERefInitialCapacity(highestHNRERefInitialCapacity), dcMax(dcMax),
        hnrePeriodRequests(hnreSettings.hnrePeriodRequests),
        interferenceTolerance(hnreSettings.hnreInterferenceTolerancePower == 0
                                      ? dex::ZERO
                                      : rff_math::exp10(-static_cast<double>(hnreSettings.hnreInterferenceTolerancePower))),
        levelCanGoDown(!interferenceTolerance.is_zero() || !hnrePeriodRequests.isDiagonal()),
        fnRefCalc(std::move(fnRefCalc)) {}


    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    void MB2ReferenceGenerator<Num, FnRefCalc>::syncReference() {

        const auto &[refSyncInterval, refSyncRadiusPower] = refSettings.sync;
        if (refSyncRadiusPower == 0 || refSyncInterval == 1) {
            z0 = static_cast<complex<Num>>(z);
        } else {
            const complex<Num> next = z0 * z0 + c0;
            const Num radius2 = next.norm_sqr();


            if (radius2 < refSyncRadius2 || refIteration % refSyncInterval == 0) {
                z0 = static_cast<complex<Num>>(z);
            } else {
                z0 = next.try_normalized_value();
            }
        }
    }
    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    void MB2ReferenceGenerator<Num, FnRefCalc>::setPrecision(const int32_t currentExp10) {
        z.set_exp10(currentExp10);
        if (hnrePeriodRequests.levels() > 0) {
            fzgAnArb.set_exp10(currentExp10);
        }
        for (auto &temp: temps) {
            temp.set_exp10(currentExp10, false);
        }
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    void MB2ReferenceGenerator<Num, FnRefCalc>::updatePrecision() {
        const int32_t currentExp10 = calcCurrentExp10();
        const int32_t exp2div64 = fixed_point_decimal::exp10_to_exp2div64(currentExp10);
        if (prevExp2div64 != exp2div64) {
            setPrecision(currentExp10);
            c = levelCenter();
            c.set_exp10(currentExp10);
            prevExp2div64 = exp2div64;
        }
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    void MB2ReferenceGenerator<Num, FnRefCalc>::tryAppendPeriodCandidate() {
        if (refIteration > 0 && minZRadius > radius2) {
            minZRadius = radius2;
            periodArray.push_back(refIteration);
        }
    }
    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    SpecialCenterType MB2ReferenceGenerator<Num, FnRefCalc>::resolveSpecialCenterType() const {
        if (c.imag.size == 0 && c.real.compare(-2) == 0) {
            return SpecialCenterType::M2;
        }

        if (c.real.size == 0 && c.imag.compare_abs(1) == 0) {
            return SpecialCenterType::PM1I;
        }
        return SpecialCenterType::NONE;
    }
    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    void MB2ReferenceGenerator<Num, FnRefCalc>::applyFormula() {

        fixed_point_complex::sqr(z, z, temps, sqrTp.get());
        fixed_point_complex::add(z, z, c);
    }
    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    void MB2ReferenceGenerator<Num, FnRefCalc>::stepOnceOptimal() {

        switch (specialCenterType) {
            using enum SpecialCenterType;
            case NONE:
                // single-threaded for this method
                updatePrecision();
                applyFormula();
                syncReference();
                break;
            case M2: {

                const bool shouldApplyZForCheckpoint =
                        refIteration % refSettings.partitionSize == refSettings.partitionSize - 1;

                z.set_exp10(-1);
                if (refIteration == 0) {
                    if (shouldApplyZForCheckpoint)
                        z.real.set(-2, true);
                    z0 = complex<Num>(Num(-2), Num(0));
                } else if (refIteration == 1) {
                    if (shouldApplyZForCheckpoint)
                        z.real.set(2, true);
                    z0 = complex<Num>(Num(2), Num(0));
                }
                break;
            }
            case PM1I: {

                const bool shouldApplyZForCheckpoint =
                        refIteration % refSettings.partitionSize == refSettings.partitionSize - 1;
                z.set_exp10(-1);
                int32_t sgn = c.imag.sgn();
                if (refIteration == 0) {
                    if (shouldApplyZForCheckpoint) {
                        z.real.set(0, true);
                        z.imag.set(sgn, true);
                    }
                    z0 = complex<Num>(Num(0), Num(sgn));
                } else if (refIteration & 1u) {
                    if (shouldApplyZForCheckpoint) {
                        z.real.set(-1, false);
                        z.imag.set(sgn, false);
                    }
                    z0 = complex<Num>(Num(-1), Num(sgn));
                } else {
                    if (shouldApplyZForCheckpoint) {
                        z.real.set(0, false);
                        z.imag.set(-sgn, false);
                    }
                    z0 = complex<Num>(Num(0), Num(-sgn));
                }
                break;
            }
        }
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    RFFResult MB2ReferenceGenerator<Num, FnRefCalc>::generate() {
        cOrig = refSettings.center.create_variant(exp10);
        cTrans = cOrig;
        if (const RFFResult result = generateRows(); result != RFFResults::SUCCESS)
            return result;
        while (isLastCaptureTooDeep()) {
            if (const RFFResult result = regenerateWithoutLastCapture(); result != RFFResults::SUCCESS)
                return result;
        }
        return RFFResults::SUCCESS;
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    RFFResult MB2ReferenceGenerator<Num, FnRefCalc>::generateRows() {
        for (size_t i = 0; i < hnrePeriodRequests.levels(); ++i) {
            const std::span request = std::as_const(hnrePeriodRequests).getLevelPeriod(i);
            if (const RFFResult result = generateRow(request, request.back()); result != RFFResults::SUCCESS)
                return result;
            if (HNREPeriodMat::isSmaller(rowPeriod, request))
                return RFFResults::SUCCESS;
        }
        return generateRow({}, highestHNRERefInitialCapacity);
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    bool MB2ReferenceGenerator<Num, FnRefCalc>::isLastCaptureTooDeep() const {
        if (hnreRows.size() < 2)
            return false;
        const HNRERowData &highest = hnreRows.back();
        return highest.mergedPeriod == hnreRows[hnreRows.size() - 2].mergedPeriod &&
               highest.dcMaxAdjusted > dex(Constants::Fractal::HNRE_MAX_DC_RADIUS);
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    RFFResult MB2ReferenceGenerator<Num, FnRefCalc>::regenerateWithoutLastCapture() {
        hnreRows.pop_back();
        periodMat.removeLast();

        // restore the state before the captured row
        const HNRERowData &captured = hnreRows.back();
        cTrans = captured.inputC;
        dcMaxAdjusted = captured.dcMaxAdjusted;
        hnreList.erase(hnreList.begin() + static_cast<int64_t>(captured.firstSegment), hnreList.end());
        hnreRows.pop_back();
        periodMat.removeLast();
        while (hnrePeriodRequests.levels() > hnreRows.size()) {
            hnrePeriodRequests.removeLast();
        }
        return generateRow({}, highestHNRERefInitialCapacity);
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    RFFResult MB2ReferenceGenerator<Num, FnRefCalc>::generateRow(const std::span<const itt::ref> request,
                                                                 const size_t initialCapacity) {
        const size_t firstSegment = hnreList.size();

        if (const RFFResult result = processRow(request, initialCapacity, true); result != RFFResults::SUCCESS)
            return result;

        if (!isEscaped() && !fpgSkipTarget.empty() && !HNREPeriodMat::isSmaller(rowPeriod, fpgSkipTarget)) {
            // The level went down earlier than necessary because the end of the period was unknown.
            // The period is known now. Process it again so that the segments do not depend on the zoom.
            const std::vector<itt::ref> period = rowPeriod;
            hnreList.erase(hnreList.begin() + static_cast<int64_t>(firstSegment), hnreList.end());
            if (const RFFResult result = processRow(period, initialCapacity, false); result != RFFResults::SUCCESS)
                return result;
        }

        finishRow();
        return RFFResults::SUCCESS;
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    RFFResult MB2ReferenceGenerator<Num, FnRefCalc>::processRow(const std::span<const itt::ref> request,
                                                                const size_t initialCapacity,
                                                                const bool detectFpgSkip) {
        if (state.interruptRequested()) {
            return RFFResults::CANCELLED;
        }
        initRow();

        while (prepareStep(request, detectFpgSkip)) {
            if (!processor)
                openSegment(initialCapacity);

            if (refIteration % Constants::Fractal::HOTPATH_INTERRUPT_CHECK_INTERVAL == 0 &&
                state.interruptRequested()) {
                return RFFResults::CANCELLED;
            }

            tryAppendPeriodCandidate();

            if (refIteration % refSettings.partitionSize == 0) {
                checkpoints.emplace_back(z, refIteration, static_cast<complex<dex>>(fzgAnPartition));
                resetPartitionAn();
                if (refIteration == 0 && rowStarted)
                    fzgAnPartition = (z0 * Num(2)).try_normalized_value();
            }
            fnRefCalc(segmentStartIteration + stepPeriod() * dex(static_cast<double>(refIteration)));
            stepOnceOptimal();
            processor->put(z0);
            ++refIteration;
            countStep();
        }
        closeSegment();
        return RFFResults::SUCCESS;
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    void MB2ReferenceGenerator<Num, FnRefCalc>::initRow() {
        const size_t row = hnreRows.size();
        resetAnBn();
        fzgAnArb.one();
        z.zero();
        z.try_realloc_inc(-z.real.exp2div64 * 2 + 2);
        c = cTrans;
        z0 = complex<Num>::ZERO;
        c0 = static_cast<complex<Num>>(c);
        w4 = complex<dex>::ZERO;
        prevExp2div64 = 0;
        specialCenterType = resolveSpecialCenterType();

        level = row;
        levelUpRadius2 = Num(0);
        rowStarted = false;
        rowPeriod.assign(row + 1, 0);
        fpgSkipTarget.clear();
        segmentStartIteration = dex::ZERO;

        maxAnDivZ = dex::ZERO;
        maxAnDivZ2 = dex::ZERO;
        maxLevelDzNormMultiplier = dex::ONE;
        maxFpgRatio = dex::ZERO;
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    void MB2ReferenceGenerator<Num, FnRefCalc>::finishRow() {
        const size_t row = hnreRows.size();
        while (level < row) {
            levelUp();
        }
        tryOverwriteApproximatedDerivatives();

        size_t firstSegment = hnreList.size();
        while (firstSegment > 0 && hnreList[firstSegment - 1].row == row) {
            --firstSegment;
        }

        const complex<dex> fzgAnDex = complex<Num>::safe_wrap(fzgAn);
        w4 = (w4 / (dex(2) * fzgAnDex * fzgAnDex)).try_normalized_value();
        hnreRows.emplace_back(z, cTrans, fzgAnArb, static_cast<complex<dex>>(fpgBn),
                              rff_math::log10(w4.norm()), dcMaxAdjusted, segmentStartIteration, maxAnDivZ, maxAnDivZ2,
                              maxFpgRatio, firstSegment, hnreList.size() - firstSegment, exp10, temps);
        periodMat.append(rowPeriod);

        dcMaxAdjusted *= hnreRows.back().dcTransform.norm();
        dcMaxAdjusted.try_normalize();

        cTrans = hnreRows.back().nextCInput;
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    void MB2ReferenceGenerator<Num, FnRefCalc>::openSegment(const size_t initialCapacity) {
        const auto [minCompressSize, compressionThresholdPower] = refSettings.compression;
        const double compressionThreshold = compressionThresholdPower <= 0 ? 0 : pow(10, -compressionThresholdPower);

        processor.emplace(minCompressSize, rowStarted ? 0 : initialCapacity,
                          ComplexApproximator<Num>(compressionThreshold));
        processor->put(z0);
        refIteration = 0;
        minZRadius = Num(1);
        periodArray = {};
        checkpoints = {};
        checkpoints.reserve(generalSettings.threads + 1);
        resetPartitionAn();
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    void MB2ReferenceGenerator<Num, FnRefCalc>::closeSegment() {
        if (!processor)
            return;
        periodArray.push_back(refIteration);
        checkpoints.emplace_back(z, refIteration, static_cast<complex<dex>>(fzgAnPartition));
        hnreList.emplace_back(std::move(*processor).finish(), hnreRows.size(), level, std::move(periodArray),
                              static_cast<Num>(levelDcMax()), std::move(checkpoints));
        processor.reset();
        segmentStartIteration += stepPeriod() * dex(static_cast<double>(refIteration));
        segmentStartIteration.try_normalize();
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    bool MB2ReferenceGenerator<Num, FnRefCalc>::prepareStep(const std::span<const itt::ref> request,
                                                            const bool detectFpgSkip) {
        radius2 = z0.norm_sqr();
        if (std::ranges::equal(rowPeriod, request))
            return false;

        if (levelCanGoDown && !hnreRows.empty())
            resolveLevel(request, detectFpgSkip);

        return tryUpdateDerivatives(detectFpgSkip) && !isEscaped();
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    void MB2ReferenceGenerator<Num, FnRefCalc>::resolveLevel(const std::span<const itt::ref> request,
                                                             const bool detectFpgSkip) {
        while (level < hnreRows.size() && radius2 < levelUpRadius2 && canStep(level + 1, request, detectFpgSkip)) {
            levelUp();
        }
        while (level > 0 && !canStep(level, request, detectFpgSkip)) {
            levelDown();
        }
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    bool MB2ReferenceGenerator<Num, FnRefCalc>::canStep(const size_t targetLevel,
                                                        const std::span<const itt::ref> request,
                                                        const bool detectFpgSkip) {
        assert(targetLevel > 0 && targetLevel <= hnreRows.size() && targetLevel <= level + 1);

        if (!request.empty()) {
            // must not step over the requested period
            std::vector<itt::ref> target = rowPeriod;
            periodMat.addStep(target, targetLevel);
            if (HNREPeriodMat::isSmaller(request, target))
                return false;
        }
        if (interferenceTolerance.is_zero())
            return true;

        auto zTarget = complex<Num>::safe_wrap(z0);
        auto bnTarget = complex<Num>::safe_wrap(fpgBn);
        if (targetLevel > level) {
            zTarget = (zTarget * hnreRows[level].dzTransform).try_normalized_value();
            bnTarget = (bnTarget / hnreRows[level].fpgBn()).try_normalized_value();
        }
        const HNRERowData &lowerRow = hnreRows[targetLevel - 1];
        const dex dcMaxTarget = targetLevel == hnreRows.size() ? dcMaxAdjusted : hnreRows[targetLevel].dcMaxAdjusted;
        const dex zRadius2 = zTarget.norm_sqr_dex();

        // a periodic point exists in this step
        if (zRadius2 * lowerRow.interferenceRatio >= interferenceTolerance)
            return false;

        if (!detectFpgSkip || !rowStarted)
            return true;

        const complex<dex> bnNext = bnTarget * zTarget * dex(2) + dex::ONE;
        if (bnNext.max() * dcMaxTarget > zRadius2 ||
            lowerRow.fpgSkipRatio(zTarget, bnTarget, dcMaxTarget) >= dex::ONE) {
            recordFpgSkip(targetLevel);
            return false;
        }
        return true;
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    void MB2ReferenceGenerator<Num, FnRefCalc>::recordFpgSkip(const size_t targetLevel) {
        std::vector<itt::ref> target = rowPeriod;
        periodMat.addStep(target, targetLevel);
        if (fpgSkipTarget.empty() || HNREPeriodMat::isSmaller(target, fpgSkipTarget))
            fpgSkipTarget = std::move(target);
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    void MB2ReferenceGenerator<Num, FnRefCalc>::levelDown() {
        closeSegment();
        const HNRERowData &lowerRow = hnreRows[level - 1];
        fzgAn = (fzgAn / static_cast<complex<Num>>(lowerRow.dzTransform)).try_normalized_value();
        maxLevelDzNormMultiplier = rff_math::try_normalized_value(maxLevelDzNormMultiplier * lowerRow.dzTransform.norm());
        fpgBn = (fpgBn * static_cast<complex<Num>>(lowerRow.fpgBn())).try_normalized_value();

        // z of the lower level is smaller, more digits are required
        const int32_t currentExp10 = calcCurrentExp10();
        setPrecision(currentExp10);
        const fixed_point_complex transform = lowerRow.fzgAn.create_variant(currentExp10);
        fixed_point_complex::div(z, z, transform, temps);
        fixed_point_complex::div(fzgAnArb, fzgAnArb, transform, temps);
        --level;
        loadLevel();
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    void MB2ReferenceGenerator<Num, FnRefCalc>::levelUp() {
        closeSegment();
        const HNRERowData &lowerRow = hnreRows[level];
        const int32_t currentExp10 = calcCurrentExp10();
        setPrecision(currentExp10);
        const fixed_point_complex transform = lowerRow.fzgAn.create_variant(currentExp10);
        fixed_point_complex::mul(z, z, transform, temps);
        fixed_point_complex::mul(fzgAnArb, fzgAnArb, transform, temps);

        fzgAn = (fzgAn * static_cast<complex<Num>>(lowerRow.dzTransform)).try_normalized_value();
        maxLevelDzNormMultiplier = rff_math::try_normalized_value(maxLevelDzNormMultiplier / lowerRow.dzTransform.norm());
        fpgBn = (fpgBn / static_cast<complex<Num>>(lowerRow.fpgBn())).try_normalized_value();
        ++level;
        loadLevel();
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    void MB2ReferenceGenerator<Num, FnRefCalc>::loadLevel() {
        z0 = static_cast<complex<Num>>(z);
        c0 = static_cast<complex<Num>>(levelCenter());
        radius2 = z0.norm_sqr();
        prevExp2div64 = 0; // c must be reloaded
        specialCenterType = SpecialCenterType::NONE;
        if (level < hnreRows.size() && !hnreRows[level].interferenceRatio.is_zero()) {
            const HNRERowData &row = hnreRows[level];
            levelUpRadius2 = static_cast<Num>(interferenceTolerance /
                                              (row.interferenceRatio * row.dzTransform.norm_sqr_dex()));
        } else {
            levelUpRadius2 = Num(0);
        }
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    void MB2ReferenceGenerator<Num, FnRefCalc>::countStep() {
        periodMat.addStep(rowPeriod, level);
        rowStarted = true;
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    std::unique_ptr<ReferenceData<Num>> MB2ReferenceGenerator<Num, FnRefCalc>::extract() && {
        result = std::make_unique<ReferenceData<Num>>(generalSettings, refSettings, std::move(cOrig), dcMax,
                                                      std::move(hnreList), std::move(periodMat), std::move(hnreRows));

        return std::move(result);
    }
    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    void MB2ReferenceGenerator<Num, FnRefCalc>::resetAnBn() {
        fzgAn = complex<Num>::ONE;
        fpgBn = complex<Num>::ZERO;
        resetPartitionAn();
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    bool MB2ReferenceGenerator<Num, FnRefCalc>::tryUpdateDerivatives(const bool detectFpg) {
        complex<Num> fpgBnTemp = fpgBn * z0 * Num(2) + Num(1);

        Num fpgRadius = fpgBnTemp.max() * Num(levelDcMax());

        if (detectFpg && rowStarted && fpgRadius > radius2) {
            return false;
        }
        if (rowStarted) {
            if (hnrePeriodRequests.levels() > 0) {
                fixed_point_complex::mul(fzgAnArb, fzgAnArb, z, temps);
                fixed_point_complex::dbl(fzgAnArb, fzgAnArb);
            }
            const complex<dex> fzgAnDivZ = complex<Num>::safe_wrap(fzgAn) / complex<Num>::safe_wrap(z0);
            w4 += fzgAnDivZ;
            if (levelCanGoDown && hnreRows.size() < hnrePeriodRequests.levels())
                updateRowProperties(fzgAnDivZ, rff_math::safe_wrap(fpgRadius));
            fzgAn = (fzgAn * z0 * Num(2)).try_normalized_value();
            fzgAnPartition = (fzgAnPartition * z0 * Num(2)).try_normalized_value();
        }

        fpgBn = fpgBnTemp.try_normalized_value();
        return true;
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc>
    void MB2ReferenceGenerator<Num, FnRefCalc>::updateRowProperties(const complex<dex> &fzgAnDivZ,
                                                                    const dex fpgRadius) {
        const auto zDex = complex<Num>::safe_wrap(z0);
        const auto bnDex = complex<Num>::safe_wrap(fpgBn);

        maxAnDivZ = std::max(maxAnDivZ, rff_math::try_normalized_value(fzgAnDivZ.norm()));
        maxAnDivZ2 = std::max(maxAnDivZ2, rff_math::try_normalized_value(fzgAnDivZ.norm() / zDex.norm() / maxLevelDzNormMultiplier));
        maxFpgRatio = std::max(maxFpgRatio, level == 0
                                                    ? rff_math::try_normalized_value(fpgRadius / zDex.norm_sqr_dex())
                                                    : hnreRows[level - 1].fpgSkipRatio(zDex, bnDex, levelDcMax()));
    }
} // namespace merutilm::rff2
