//
// Created by Merutilm on 11/8/26.
//

#pragma once
#include "../app/FnListeners.hpp"
#include "../calc/templates.hpp"
#include "../constants/FractalConstants.hpp"
#include "../data/HNREReferenceData.hpp"
#include "../parallel/ParallelRenderState.h"
#include "../settings/FrtGeneralSettings.hpp"
#include "../settings/FrtReferenceSettings.hpp"
#include "ComplexApproximator.hpp"
#include "MB2Locator.hpp"
#include "RFFResult.hpp"
#include "ReferenceCheckpoint.hpp"
#include "srpc_module/SRPCProcessor.hpp"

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

    template<Number Num, FnListeners::FnRefCalc FnRefCalc, FnListeners::FnLocate FnLocate>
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

        // if empty: no HNRE, using full orbit calculation
        std::vector<HNREReferenceData<Num>> hnreList;
        std::vector<itt::ref> hnrePeriodRequests;

        FnRefCalc fnRefCalc;
        FnLocate fnLocate;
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

        complex<Num> fzgAn = complex<Num>::ONE;
        complex<Num> fpgBn = complex<Num>::ZERO;
        complex<Num> fzgAnPartition = complex<Num>::ONE;
        dex dcMaxAdjusted = dcMax;


        void resetPartitionAn() { fzgAnPartition = complex<Num>::ONE; }

        Num radius2;
        std::vector<itt::ref> periodArray = std::vector<itt::ref>();

        // result
        std::unique_ptr<ReferenceData<Num>> result;

    public:
        explicit MB2ReferenceGenerator(const ParallelRenderState &state, const FrtGeneralSettings &generalSettings,
                                       const FrtReferenceSettings &refSettings, int32_t exp10,
                                       size_t highestHNRERefInitialCapacity, dex dcMax,
                                       std::vector<itt::ref> requestedHNREPeriods, FnRefCalc &&fnRefCalc,
                                       FnLocate &&fnLocate);


        RFFResult generate();

        std::unique_ptr<ReferenceData<Num>> extract() &&;

    private:
        [[nodiscard]] RFFResult hnreGenerate(dex periodMultiplier, size_t initialCapacity, itt::ref periodLimit,
                                             dex &mergedPeriod);

        void resetAnBn();

        bool tryUpdateDerivatives(itt::ref periodLimit);

        void syncReference();
        void setPrecision(int32_t currentExp10);

        void updatePrecision(int32_t &prevExp2div64);

        void tryAppendPeriodCandidate(Num &minZRadius, Num radius2);

        SpecialCenterType resolveSpecialCenterType() const;

        void applyFormula();

        void stepOnceOptimal(int32_t &prevExp2div64, SpecialCenterType specialCenterType);
    };
    template<Number Num, FnListeners::FnRefCalc FnRefCalc, FnListeners::FnLocate FnLocate>
    MB2ReferenceGenerator<Num, FnRefCalc, FnLocate>::MB2ReferenceGenerator(
            const ParallelRenderState &state, const FrtGeneralSettings &generalSettings,
            const FrtReferenceSettings &refSettings, const int32_t exp10, const size_t highestHNRERefInitialCapacity,
            const dex dcMax, std::vector<itt::ref> requestedHNREPeriods, FnRefCalc &&fnRefCalc, FnLocate &&fnLocate) :
        state(state), generalSettings(generalSettings), refSettings(refSettings), exp10(exp10),
        highestHNRERefInitialCapacity(highestHNRERefInitialCapacity), dcMax(dcMax),
        hnrePeriodRequests(std::move(requestedHNREPeriods)), fnRefCalc(std::move(fnRefCalc)),
        fnLocate(std::move(fnLocate)) {}


    template<Number Num, FnListeners::FnRefCalc FnRefCalc, FnListeners::FnLocate FnLocate>
    void MB2ReferenceGenerator<Num, FnRefCalc, FnLocate>::syncReference() {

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

    template<Number Num, FnListeners::FnRefCalc FnRefCalc, FnListeners::FnLocate FnLocate>
    void MB2ReferenceGenerator<Num, FnRefCalc, FnLocate>::setPrecision(const int32_t currentExp10) {
        z.set_exp10(currentExp10);
        c = cTrans;
        c.set_exp10(currentExp10);
        for (auto &temp: temps) {
            temp.set_exp10(currentExp10, false);
        }
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc, FnListeners::FnLocate FnLocate>
    void MB2ReferenceGenerator<Num, FnRefCalc, FnLocate>::updatePrecision(int32_t &prevExp2div64) {
        const int32_t currentExp10 = std::min(-1, exp10 + static_cast<int>(rff_math::log10_approx(fzgAn.max())));
        const int32_t exp2div64 = fixed_point_decimal::exp10_to_exp2div64(currentExp10);
        if (prevExp2div64 != exp2div64) {
            setPrecision(currentExp10);
            prevExp2div64 = exp2div64;
        }
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc, FnListeners::FnLocate FnLocate>
    void MB2ReferenceGenerator<Num, FnRefCalc, FnLocate>::tryAppendPeriodCandidate(Num &minZRadius, Num radius2) {
        if (refIteration > 0 && minZRadius > radius2) {
            minZRadius = radius2;
            periodArray.push_back(refIteration);
        }
    }
    template<Number Num, FnListeners::FnRefCalc FnRefCalc, FnListeners::FnLocate FnLocate>
    SpecialCenterType MB2ReferenceGenerator<Num, FnRefCalc, FnLocate>::resolveSpecialCenterType() const {
        if (c.imag.size == 0 && c.real.compare(-2) == 0) {
            return SpecialCenterType::M2;
        }

        if (c.real.size == 0 && c.imag.compare_abs(1) == 0) {
            return SpecialCenterType::PM1I;
        }
        return SpecialCenterType::NONE;
    }
    template<Number Num, FnListeners::FnRefCalc FnRefCalc, FnListeners::FnLocate FnLocate>
    void MB2ReferenceGenerator<Num, FnRefCalc, FnLocate>::applyFormula() {

        fixed_point_complex::sqr(z, z, temps, sqrTp.get());
        fixed_point_complex::add(z, z, c);
    }
    template<Number Num, FnListeners::FnRefCalc FnRefCalc, FnListeners::FnLocate FnLocate>
    void MB2ReferenceGenerator<Num, FnRefCalc, FnLocate>::stepOnceOptimal(int32_t &prevExp2div64,
                                                                          const SpecialCenterType specialCenterType) {

        switch (specialCenterType) {
            using enum SpecialCenterType;
            case NONE:
                // single-threaded for this method
                updatePrecision(prevExp2div64);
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

    template<Number Num, FnListeners::FnRefCalc FnRefCalc, FnListeners::FnLocate FnLocate>
    RFFResult MB2ReferenceGenerator<Num, FnRefCalc, FnLocate>::generate() {
        cOrig = refSettings.center.create_variant(exp10);
        cTrans = cOrig;
        dex periodMultiplier = dex::ONE;
        dex mergedPeriod = dex::ONE;
        for (const itt::ref hnrePeriod: hnrePeriodRequests) {
            if (RFFResult result;
                (result = hnreGenerate(periodMultiplier, hnrePeriod, hnrePeriod, mergedPeriod)) != RFFResult::SUCCESS) {
                return result;
            }

            periodMultiplier *= hnrePeriod;
            if (hnreList.back().longestPeriod() < hnrePeriod)
                return RFFResult::SUCCESS;

            periodMultiplier.try_normalize();
            mergedPeriod.try_normalize();
        }
        return hnreGenerate(periodMultiplier, highestHNRERefInitialCapacity, 0, mergedPeriod);
    }


    template<Number Num, FnListeners::FnRefCalc FnRefCalc, FnListeners::FnLocate FnLocate>
    RFFResult
    MB2ReferenceGenerator<Num, FnRefCalc, FnLocate>::hnreGenerate(const dex periodMultiplier, size_t initialCapacity,
                                                                  const itt::ref periodLimit, dex &mergedPeriod) {
        if (state.interruptRequested()) {
            return RFFResult::TERMINATED;
        }
        resetAnBn();
        checkpoints.clear();
        checkpoints.reserve(generalSettings.threads + 1);
        z.zero();
        z.try_realloc_inc(-z.real.exp2div64 * 2 + 2);
        c = cTrans;
        z0 = complex<Num>::ZERO;
        c0 = static_cast<complex<Num>>(c);

        auto bailoutSqr = Num(generalSettings.bailout * generalSettings.bailout);


        Num minZRadius = Num(1);
        auto [minCompressSize, compressionThresholdPower] = refSettings.compression;

        const double compressionThreshold = compressionThresholdPower <= 0 ? 0 : pow(10, -compressionThresholdPower);

        SRPCProcessor<itt::ref, complex<Num>, ComplexApproximator<Num>> processor(
                minCompressSize, initialCapacity, ComplexApproximator<Num>(compressionThreshold));
        processor.put(complex<Num>::ZERO);


        int32_t prevExp2div64 = 0;

        const SpecialCenterType specialCenterType = resolveSpecialCenterType();


        for (refIteration = 0; tryUpdateDerivatives(periodLimit) && z0.norm_sqr() < bailoutSqr; ++refIteration) {
            if (refIteration % Constants::Fractal::HOTPATH_INTERRUPT_CHECK_INTERVAL == 0 &&
                state.interruptRequested()) {
                return RFFResult::TERMINATED;
            }

            tryAppendPeriodCandidate(minZRadius, radius2);

            if (refIteration % refSettings.partitionSize == 0) {
                checkpoints.emplace_back(z, refIteration, static_cast<complex<dex>>(fzgAnPartition));
                resetPartitionAn();
            }
            fnRefCalc(periodMultiplier * refIteration);
            stepOnceOptimal(prevExp2div64, specialCenterType);
            processor.put(z0);
        }


        periodArray.push_back(refIteration);
        checkpoints.emplace_back(z, refIteration, static_cast<complex<dex>>(fzgAnPartition));

        dex prevMergedPeriod = mergedPeriod;
        mergedPeriod *= dex(refIteration);

        setPrecision(exp10);
        fixed_point_complex nucleusOffApprox(exp10);
        ReferenceUtils::calcCenterOffset(nucleusOffApprox, z, fixed_point_complex(fpgBn.re, fpgBn.im, exp10), temps);

        if (periodLimit == 0) {
            //approximate nucleus
            fixed_point_complex nextCInput(exp10);
            fixed_point_complex fzgAnArb(fzgAn.re, fzgAn.im, exp10);
            fixed_point_complex nucleusApprox(exp10);
            fixed_point_complex::add(nucleusApprox, c, nucleusOffApprox);

            fixed_point_complex::mul(nextCInput, fzgAnArb, z, temps);
            fixed_point_complex zero(exp10);

            hnreList.emplace_back(std::move(processor).finish(), nucleusApprox, nucleusOffApprox, static_cast<complex<dex>>(fzgAn), static_cast<complex<dex>>(fpgBn),
                                  nextCInput, std::move(periodArray), prevMergedPeriod, mergedPeriod,
                                  static_cast<Num>(dcMaxAdjusted));

        }else {
            //accurate nucleus for next HNRE input
            MB2NucleusInfo nucleusInfo;
            RFFResult result = MB2Locator(state, cTrans, nucleusOffApprox, checkpoints, refSettings, generalSettings,
                       ExpLocatorSettings{.burst = false}, std::function(fnLocate))
                    .stmsLocateNucleus(exp10, &nucleusInfo);

            if (result != RFFResult::SUCCESS) {
                return RFFResult::ERROR_HNRE_FAILED;
            }

            fixed_point_complex nextCInput(exp10);
            fixed_point_complex::mul(nextCInput, nucleusInfo.fzgAn, z, temps);
            fixed_point_complex zero(exp10);
#ifndef NDEBUG
            vkh::logger::log("\nPeriod {} Nucleus Found!\n Re: {}\n Im: {}", Utilities::numToString(mergedPeriod), nucleusInfo.nucleus.real.to_string(), nucleusInfo.nucleus.imag.to_string());
#endif
            hnreList.emplace_back(std::move(processor).finish(), nucleusInfo.nucleus, zero, static_cast<complex<dex>>(nucleusInfo.fzgAn), static_cast<complex<dex>>(nucleusInfo.fpgBn),
                                  nextCInput, std::move(periodArray), prevMergedPeriod, mergedPeriod,
                                  static_cast<Num>(dcMaxAdjusted));

        }




        dcMaxAdjusted *= hnreList.back().dcTransform.norm();
        dcMaxAdjusted.try_normalize();

        cTrans = hnreList.back().hnreNextCInput;

        return RFFResult::SUCCESS;
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc, FnListeners::FnLocate FnLocate>
    std::unique_ptr<ReferenceData<Num>> MB2ReferenceGenerator<Num, FnRefCalc, FnLocate>::extract() && {
        result = std::make_unique<ReferenceData<Num>>(generalSettings, refSettings, std::move(cOrig), dcMax,
                                                      std::move(hnreList), std::move(checkpoints));

        return std::move(result);
    }
    template<Number Num, FnListeners::FnRefCalc FnRefCalc, FnListeners::FnLocate FnLocate>
    void MB2ReferenceGenerator<Num, FnRefCalc, FnLocate>::resetAnBn() {
        fzgAn = complex<Num>::ONE;
        fpgBn = complex<Num>::ZERO;
        resetPartitionAn();
    }

    template<Number Num, FnListeners::FnRefCalc FnRefCalc, FnListeners::FnLocate FnLocate>
    bool MB2ReferenceGenerator<Num, FnRefCalc, FnLocate>::tryUpdateDerivatives(itt::ref periodLimit) {
        radius2 = z0.norm_sqr();
        complex<Num> fpgBnTemp = fpgBn * z0 * Num(2) + Num(1);
        Num fpgRadius = fpgBnTemp.max() * Num(dcMaxAdjusted);

        if (refIteration > 0 && fpgRadius > radius2 || (periodLimit != 0 && refIteration == periodLimit)) {
            return false;
        }
        if (refIteration > 0) {
            fzgAn = (fzgAn * z0 * Num(2)).try_normalized_value();
            fzgAnPartition = (fzgAnPartition * z0 * Num(2)).try_normalized_value();
        }

        fpgBn = fpgBnTemp.try_normalized_value();
        return true;
    }
} // namespace merutilm::rff2
