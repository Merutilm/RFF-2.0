//
// Created by Merutilm on 2025-05-18.
// Modified by Claude Opus 5.6 on 2026-12-22.
//

#pragma once

#include "../parallel/ParallelRenderState.h"
#include "../settings/FrtGeneralSettings.hpp"
#include "../settings/FrtHNRESettings.hpp"
#include "../settings/FrtPerturbationSettings.hpp"
#include "IterationView.hpp"
#include "MB2MPAGenerator.hpp"
#include "Perturbator.h"

namespace merutilm::rff2 {


    struct MB2PerturbatorBase : Perturbator {

        ParallelRenderState &state;
        complex<dex> off = complex<dex>::ZERO;

    protected:
        const FrtGeneralSettings &generalSettings;
        const FrtPerturbationSettings &ptbSettings;
        const FrtHNRESettings &hnreSettings;
        const dex maxIteration = rff_math::exp10(ptbSettings.logMaxIteration);
        const itt::ptb maxIteration0 = static_cast<itt::ptb>(maxIteration);
        const float interiorDetectRadius =
                ptbSettings.interiorDetectRadiusPower == 0 ? 0 : pow(10, -ptbSettings.interiorDetectRadiusPower);
        const double bailout2 = generalSettings.bailout * generalSettings.bailout;
        const double hnreRadiusThreshold = std::pow(10, -hnreSettings.hnreRadiusThresholdPower);

    public:
        MB2PerturbatorBase(ParallelRenderState &state, const FrtGeneralSettings &generalSettings,
                           const FrtPerturbationSettings &ptbSettings, const FrtHNRESettings &hnreSettings) :
            state(state), generalSettings(generalSettings), ptbSettings(ptbSettings), hnreSettings(hnreSettings) {}
    };

    template<Number Num>
    struct HNREDerivativeCandidate {
        complex<Num> z;
        itt::ptb iteration;
    };

    template<Number Num>
    struct MB2Perturbator final : MB2PerturbatorBase {
        using numtype = Num;

        static constexpr uint32_t PERIODIC_POINT_HISTORY_LENGTH = 8;
        const ReferenceData<Num> &reference;
        const MPAData<Num> &mpa;

        explicit MB2Perturbator(ParallelRenderState &state, const FrtGeneralSettings &generalSettings,
                                const FrtPerturbationSettings &ptbSettings, const FrtHNRESettings &hnreSettings,
                                const ReferenceData<Num> &reference, const MPAData<Num> &table) :
            MB2PerturbatorBase(state, generalSettings, ptbSettings, hnreSettings), reference(reference), mpa(table) {}

        ~MB2Perturbator() override = default;

        void compute(IterationView &itView, const complex<Num> &dc, std::vector<HNREReferenceView<Num>> &referenceViews,
                     std::vector<std::optional<HNREMPAView<Num>>> &mpaViews) const noexcept;

    private:
        [[nodiscard]] itt::ptb remainedIteration(const dex iteration) const {
            const dex remained = maxIteration - iteration;
            return remained >= dex(static_cast<double>(itt::PTB_MAX >> 1)) ? itt::PTB_MAX >> 1
                                                                          : static_cast<itt::ptb>(remained);
        }

        [[nodiscard]] bool checkInteriorBasic(const complex<Num> &c) const;

        bool checkInteriorAndApply(const complex<Num> &dz, std::array<complex<Num>, 8> &pdz,
                                   const HNREMPAData<Num> &data, int &pdzIndex) const;

        void applyMPApproximation(HNREReferenceView<Num> &referenceView, HNREMPAView<Num> &mpaView, complex<Num> &dz,
                                  const complex<Num> &dc, itt::ptb &iteration, itt::ref &refIteration) const;

        static void updateDistance(const complex<Num> &z, double &prevDistance2, double &currDistance2);

        static bool tryRebase(HNREReferenceView<Num> &view, const complex<Num> &z, complex<Num> &dz,
                              itt::ref &refIteration, itt::ref maxRefIteration);


        static void perturbationStep(HNREReferenceView<Num> &view, complex<Num> &dz, const complex<Num> &dc,
                                     itt::ptb &iteration, itt::ref &refIteration);

        void computeIterationInternal(IterationView &itView, const complex<Num> &dc,
                                      HNREReferenceView<Num> &referenceView, HNREMPAView<Num> *mpaView) const noexcept;

        void hnreComputeIterationInternal(IterationView &itView, const complex<Num> &dc,
                                          std::vector<HNREReferenceView<Num>> &referenceViews,
                                          std::vector<std::optional<HNREMPAView<Num>>> &mpaViews) const noexcept;

        void hnreIterate(complex<Num> &dz, const HNREMPAData<Num> &data, const complex<Num> &dc, itt::ptb &intIter,
                         double &decIter, bool &maxReached, itt::ptb &absIter, itt::ptb hnreMaxIter,
                         HNREReferenceView<Num> &referenceView, HNREMPAView<Num> *mpaView,
                         HNREDerivativeCandidate<Num> *candidate) const noexcept;
    };

    template<Number Num>
    void MB2Perturbator<Num>::compute(IterationView &itView, const complex<Num> &dc,
                                      std::vector<HNREReferenceView<Num>> &referenceViews,
                                      std::vector<std::optional<HNREMPAView<Num>>> &mpaViews) const noexcept {
        // the modular values are generated at PixelIterationBuffer::publish()
        if (mpa.hnreList.size() == 1) {
            computeIterationInternal(itView, dc, referenceViews[0], mpaViews[0].has_value() ? &*mpaViews[0] : nullptr);
        } else {
            hnreComputeIterationInternal(itView, dc, referenceViews, mpaViews);
        }
    }

    template<Number Num>
    bool MB2Perturbator<Num>::checkInteriorBasic(const complex<Num> &c) const {
        if (rff_math::is_zero(c.im) && c.re < Num(0.25) && c.re >= Num(-2))
            return true;

        const auto cr = static_cast<double>(c.re);
        const auto ci = static_cast<double>(c.im);

        // fast calculation of main bulb
        const auto crm025 = cr - 0.25;
        const auto crm025rs = crm025 * crm025 + ci * ci;
        if (crm025rs < 0.5 * (std::sqrt(crm025rs) - crm025))
            return true;

        if (const auto crp100 = cr + 1; crp100 * crp100 + ci * ci < 0.0625)
            return true;


        return false;
    }
    template<Number Num>
    bool MB2Perturbator<Num>::checkInteriorAndApply(const complex<Num> &dz,
                                                    std::array<complex<Num>, PERIODIC_POINT_HISTORY_LENGTH> &pdz,
                                                    const HNREMPAData<Num> &data, int &pdzIndex) const {
        if (interiorDetectRadius == 0)
            return false;

        for (const complex<Num> &pdz0: pdz) {
            Num rad = (pdz0 - dz).max();
            if (rad * rad < interiorDetectRadius * data.hnreTarget->dcMaxAdjusted) {
                return true;
            }
        }

        pdz[pdzIndex++] = dz;
        if (pdzIndex == pdz.size())
            pdzIndex = 0;

        return false;
    }
    template<Number Num>
    void MB2Perturbator<Num>::applyMPApproximation(HNREReferenceView<Num> &referenceView, HNREMPAView<Num> &mpaView,
                                                   complex<Num> &dz, const complex<Num> &dc, itt::ptb &iteration,
                                                   itt::ref &refIteration) const {
        if (const PA<Num> *paPtr = mpaView.lookup(referenceView, refIteration, dz); paPtr != nullptr) {
            const PA<Num> &pa = *paPtr;

            dz = pa.apply(dz, dc);
            iteration += pa.skip;
            refIteration += pa.skip;
        }
    }


    template<Number Num>
    void MB2Perturbator<Num>::updateDistance(const complex<Num> &z, double &prevDistance2, double &currDistance2) {
        prevDistance2 = currDistance2;
        currDistance2 = static_cast<complex<double>>(z).norm_sqr();
    }


    template<Number Num>
    bool MB2Perturbator<Num>::tryRebase(HNREReferenceView<Num> &view, const complex<Num> &z, complex<Num> &dz,
                                        itt::ref &refIteration, const itt::ref maxRefIteration) {
        if (refIteration == maxRefIteration || z.max() < dz.max()) {
            view.reset();
            refIteration = 0;
            dz = z;
            return true;
        }
        return false;
    }


    template<Number Num>
    void MB2Perturbator<Num>::perturbationStep(HNREReferenceView<Num> &view, complex<Num> &dz, const complex<Num> &dc,
                                               itt::ptb &iteration, itt::ref &refIteration) {
        dz = (view.get() * 2 + dz) * dz + dc;
        view.next();

        ++iteration;
        ++refIteration;
    }


    template<Number Num>
    void MB2Perturbator<Num>::computeIterationInternal(IterationView &itView, const complex<Num> &dc,
                                                       HNREReferenceView<Num> &referenceView,
                                                       HNREMPAView<Num> *mpaView) const noexcept {


        itt::ptb intIter = 0;
        double decIter = 0;
        bool maxReached = false;

        itt::ptb absIteration = 0;
        complex<Num> dz = complex<Num>::ZERO;

        hnreIterate(dz, mpa.hnreList[0], dc + static_cast<complex<Num>>(off), intIter, decIter, maxReached,
                    absIteration, maxIteration0, referenceView, mpaView, nullptr);

        double logIt;
        if (ptbSettings.absoluteIterationMode) {
            const itt::ptb absIter = std::max(absIteration, static_cast<itt::ptb>(1));
            logIt = rff_math::log10(static_cast<double>(absIter));
            itView.iterationsArray[0] = absIter;
            *itView.decIteration = 0;
        } else {
            logIt = maxReached ? ptbSettings.logMaxIteration : rff_math::log10(intIter + decIter);
            itView.iterationsArray[0] = maxReached ? itt::PTB_MAX : intIter;
            *itView.decIteration = decIter;
        }

        *itView.logIteration = logIt;
    }


    template<Number Num>
    void MB2Perturbator<Num>::hnreComputeIterationInternal(
            IterationView &itView, const complex<Num> &dc, std::vector<HNREReferenceView<Num>> &referenceViews,
            std::vector<std::optional<HNREMPAView<Num>>> &mpaViews) const noexcept {
        complex<Num> dz = complex<Num>::ZERO;
        complex<Num> dcAdjusted = dc + static_cast<complex<Num>>(off);
        itt::ptb absIteration = 0;
        dex iteration(0);

        for (size_t i = 0; i < mpa.hnreList.size() - 1; ++i) {
            dcAdjusted *= static_cast<complex<Num>>(mpa.hnreList[i].hnreTarget->dcTransform);
        }
        HNREDerivativeCandidate<Num> candidate;

        bool maxReached = false;

        for (size_t i = mpa.hnreList.size(); i > 0; --i) {
            const HNREMPAData<Num> &data = mpa.hnreList[i - 1];
            auto &referenceView = referenceViews[i - 1];
            auto &mpaView = mpaViews[i - 1];
            auto *const mpaViewPtr = mpaView.has_value() ? &*mpaView : nullptr;

            if (maxReached || iteration >= maxIteration) {
                maxReached = true;
                break;
            }

            const itt::ptb hnreMaxIteration =
                    data.hnreTarget->longestPeriod() * hnreSettings.hnreMaxIterationMultiplier;
            if (i > 1) {
                hnreIterate(dz, data, dcAdjusted, itView.iterationsArray[i - 1], *itView.decIteration, maxReached, absIteration, hnreMaxIteration, referenceView,
                            mpaViewPtr, &candidate);
            } else {
                hnreIterate(dz, data, dcAdjusted, itView.iterationsArray[0], *itView.decIteration, maxReached, absIteration,
                            remainedIteration(iteration), referenceView,
                            mpaViewPtr, nullptr);
            }
            iteration += dex(itView.iterationsArray[i - 1]) * data.hnreTarget->prevMergedPeriod;
            iteration.try_normalize();

            if (i > 1) {
                dz /= static_cast<complex<Num>>(mpa.hnreList[i - 2].hnreTarget->dzTransform);
                dcAdjusted /= static_cast<complex<Num>>(mpa.hnreList[i - 2].hnreTarget->dcTransform);
            }
        }
        if (ptbSettings.absoluteIterationMode) {
            // the actual loop count has no relation to the period of each level
            const itt::ptb absIter = std::max(absIteration, static_cast<itt::ptb>(1));
            std::ranges::fill(itView.iterationsArray, 0);
            itView.iterationsArray[0] = absIter;
            *itView.decIteration = 0;
            *itView.logIteration = rff_math::log10(static_cast<double>(absIter));
        } else {
            if (maxReached)
                itView.iterationsArray[0] = itt::PTB_MAX;
            *itView.logIteration = maxReached ? ptbSettings.logMaxIteration : rff_math::log10(iteration + *itView.decIteration);
        }
    }


    template<Number Num>
    void MB2Perturbator<Num>::hnreIterate(complex<Num> &dz, const HNREMPAData<Num> &data, const complex<Num> &dc,
                                          itt::ptb &intIter, double &decIter, bool &maxReached, itt::ptb &absIter,
                                          const itt::ptb hnreMaxIter, HNREReferenceView<Num> &referenceView,
                                          HNREMPAView<Num> *mpaView,
                                          HNREDerivativeCandidate<Num> *candidate) const noexcept {
        if (state.interruptRequested())
            return;

        // field reference
        if (candidate) {
            candidate->z = dz;
            candidate->iteration = 0;
        }

        const itt::ref maxRefIteration = data.hnreTarget->longestPeriod();

        referenceView.reset();
        if (mpaView)
            mpaView->reset();
        // basic interior detection

        // referenceView.next();
        // if (checkInteriorBasic(referenceView.get() + dc)) {
        //     accIteration = maxIteration;
        //     return;
        // }
        // referenceView.reset();

        // generate initial iteration and dz
        itt::ref refIteration = 0;

        // init local variables
        std::array<complex<Num>, PERIODIC_POINT_HISTORY_LENGTH> pdz = {};
        int pdzIndex = 0;
        double currDistance2 = 0;
        double prevDistance2 = 0;

        // start!!
        for (intIter = 0; currDistance2 <= bailout2 && intIter < hnreMaxIter; ++absIter) {

            assert(refIteration < maxRefIteration);
            perturbationStep(referenceView, dz, dc, intIter, refIteration);

            const complex<Num> z = referenceView.get() + dz;
            if (tryRebase(referenceView, z, dz, refIteration, maxRefIteration) &&
                checkInteriorAndApply(dz, pdz, data, pdzIndex)) {
                maxReached = true;
                return;
            }

            dz = dz.try_normalized_value();

            updateDistance(z, prevDistance2, currDistance2);
            if (candidate && currDistance2 < hnreRadiusThreshold) {
                candidate->z = z;
                candidate->iteration = intIter;
            }

            if (mpaView)
                applyMPApproximation(referenceView, *mpaView, dz, dc, intIter, refIteration);

            if ((absIter + 1) % Constants::Fractal::HOTPATH_INTERRUPT_CHECK_INTERVAL == 0 && state.interruptRequested())
                return;
        }

        // refine the result
        if (intIter >= hnreMaxIter && currDistance2 <= bailout2) {
            maxReached = true;
        } else if (candidate) {
            dz = candidate->z;
            intIter = candidate->iteration;
        } else {
            assert(prevDistance2 <= bailout2 && currDistance2 >= bailout2);
            const double prevDistance = std::sqrt(prevDistance2);
            const double currDistance = std::sqrt(currDistance2);
            decIter = ptbSettings.smoothIteration
                              ? FrtDecimalizeIterationMethodUtil::getExteriorDoubleValueIterationRatio(
                                        prevDistance, currDistance, generalSettings.bailout)
                              : 0;
        }
    }
} // namespace merutilm::rff2
