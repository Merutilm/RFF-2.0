//
// Created by Merutilm on 2025-05-18.
//

#pragma once

#include "../parallel/ParallelRenderState.h"
#include "../settings/FrtGeneralSettings.hpp"
#include "../settings/FrtPerturbationSettings.hpp"
#include "MB2MPAGenerator.hpp"
#include "Perturbator.h"
#include "../settings/FrtHNRESettings.hpp"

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

        [[nodiscard]] double compute(const complex<Num> &dc, std::vector<HNREReferenceView<Num>> &referenceViews,
                                     std::vector<std::optional<HNREMPAView<Num>>> &mpaViews) const noexcept;

    private:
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

        double computeLogIterationInternal(const complex<Num> &dc, HNREReferenceView<Num> &referenceView,
                                           HNREMPAView<Num> *mpaView) const noexcept;

        double hnreComputeLogIterationInternal(const complex<Num> &dc,
                                               std::vector<HNREReferenceView<Num>> &referenceViews,
                                               std::vector<std::optional<HNREMPAView<Num>>> &mpaViews) const noexcept;

        void hnreIterate(complex<Num> &dz, const HNREMPAData<Num> &data, const complex<Num> &dc, dex &accIteration,
                         itt::ptb hnreMaxIteration, itt::ptb &absIteration, HNREReferenceView<Num> &referenceView,
                         HNREMPAView<Num> *mpaView, HNREDerivativeCandidate<Num> *candidate) const noexcept;
    };

    template<Number Num>
    double MB2Perturbator<Num>::compute(const complex<Num> &dc, std::vector<HNREReferenceView<Num>> &referenceViews,
                                        std::vector<std::optional<HNREMPAView<Num>>> &mpaViews) const noexcept {
        if (mpa.hnreList.size() == 1) {
            return computeLogIterationInternal(dc, referenceViews[0],
                                               mpaViews[0].has_value() ? &*mpaViews[0] : nullptr);
        } else {
            return hnreComputeLogIterationInternal(dc, referenceViews, mpaViews);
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
    double MB2Perturbator<Num>::computeLogIterationInternal(const complex<Num> &dc,
                                                            HNREReferenceView<Num> &referenceView,
                                                            HNREMPAView<Num> *mpaView) const noexcept {
        dex iteration = dex::ZERO;
        itt::ptb absIteration = 0;
        complex<Num> dz = complex<Num>::ZERO;

        hnreIterate(dz, mpa.hnreList[0], dc + static_cast<complex<Num>>(off), iteration, maxIteration0, absIteration, referenceView, mpaView, nullptr);
        if (ptbSettings.absoluteIterationMode) {
            return rff_math::log10(static_cast<double>(std::max(absIteration, static_cast<itt::ptb>(1))));
        } else {
            return iteration >= maxIteration ? ptbSettings.logMaxIteration : rff_math::log10(iteration);
        }
    }


    template<Number Num>
    double MB2Perturbator<Num>::hnreComputeLogIterationInternal(
            const complex<Num> &dc, std::vector<HNREReferenceView<Num>> &referenceViews,
            std::vector<std::optional<HNREMPAView<Num>>> &mpaViews) const noexcept {
        complex<Num> dz = complex<Num>::ZERO;
        complex<Num> dcAdjusted = dc +  static_cast<complex<Num>>(off);
        itt::ptb absIteration = 0;
        dex iteration(0);
        for (size_t i = 0; i < mpa.hnreList.size() - 1; ++i) {
            dcAdjusted *= static_cast<complex<Num>>(mpa.hnreList[i].hnreTarget->dcTransform);
        }
        HNREDerivativeCandidate<Num> candidate;

        for (size_t i = mpa.hnreList.size(); i > 0; --i) {
            const HNREMPAData<Num> &data = mpa.hnreList[i - 1];
            auto &referenceView = referenceViews[i - 1];
            auto &mpaView = mpaViews[i - 1];
            auto *const mpaViewPtr = mpaView.has_value() ? &*mpaView : nullptr;

            if (iteration >= maxIteration)
                return ptbSettings.absoluteIterationMode ? rff_math::log10(static_cast<double>(absIteration))
                                                         : ptbSettings.logMaxIteration;

            if (iteration + data.hnreTarget->mergedPeriod * hnreSettings.hnreMaxIterationMultiplier == iteration) {
                return ptbSettings.absoluteIterationMode
                               ? rff_math::log10(static_cast<double>(absIteration))
                               : rff_math::log10(iteration); // precision cutting. no longer available
            }

            const itt::ptb hnreMaxIteration =
                    data.hnreTarget->longestPeriod() * hnreSettings.hnreMaxIterationMultiplier;
            if (i > 1) {
                hnreIterate(dz, data, dcAdjusted, iteration, hnreMaxIteration, absIteration, referenceView, mpaViewPtr,
                            &candidate);
            } else {
                hnreIterate(dz, data, dcAdjusted, iteration, static_cast<itt::ptb>(maxIteration - iteration),
                            absIteration, referenceView, mpaViewPtr, nullptr);
            }

            iteration.try_normalize();

            if (i > 1) {
                dz /= static_cast<complex<Num>>(mpa.hnreList[i - 2].hnreTarget->dzTransform);
                dcAdjusted /= static_cast<complex<Num>>(mpa.hnreList[i - 2].hnreTarget->dcTransform);
            }
        }
        if (ptbSettings.absoluteIterationMode) {
            return rff_math::log10(static_cast<double>(std::max(absIteration, static_cast<itt::ptb>(1))));
        } else {
            return iteration >= maxIteration ? ptbSettings.logMaxIteration : rff_math::log10(iteration);
        }
    }


    template<Number Num>
    void MB2Perturbator<Num>::hnreIterate(complex<Num> &dz, const HNREMPAData<Num> &data, const complex<Num> &dc,
                                          dex &accIteration, const itt::ptb hnreMaxIteration, itt::ptb &absIteration,
                                          HNREReferenceView<Num> &referenceView, HNREMPAView<Num> *mpaView,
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
        // HNREReferenceView<Num> referenceView = data.hnreTarget->makeReferenceView();
        // std::optional<HNREMPAView<Num>> mpaView = std::nullopt;
        // if (data.buffer)
        //     mpaView.emplace(data.makeMPAView());
        // referenceView.next();
        // if (checkInteriorBasic(referenceView.get() + dc0)) {
        //     accIteration = maxIteration;
        //     return;
        // }
        // referenceView.reset();

        // generate initial iteration and dz
        itt::ptb iteration = 0;
        itt::ref refIteration = 0;

        // init local variables
        std::array<complex<Num>, PERIODIC_POINT_HISTORY_LENGTH> pdz = {};
        int pdzIndex = 0;
        double currDistance2 = 0;
        double prevDistance2 = 0;

        // start!!
        for (; currDistance2 <= bailout2 && iteration < hnreMaxIteration; ++absIteration) {

            assert(refIteration < maxRefIteration);
            perturbationStep(referenceView, dz, dc, iteration, refIteration);

            const complex<Num> z = referenceView.get() + dz;
            if (tryRebase(referenceView, z, dz, refIteration, maxRefIteration) &&
                checkInteriorAndApply(dz, pdz, data, pdzIndex)) {
                accIteration = maxIteration;
                return;
            }

            dz = dz.try_normalized_value();

            updateDistance(z, prevDistance2, currDistance2);
            if (candidate && currDistance2 < hnreRadiusThreshold) {
                candidate->z = z;
                candidate->iteration = iteration;
            }

            if (mpaView)
                applyMPApproximation(referenceView, *mpaView, dz, dc, iteration, refIteration);

            if ((absIteration + 1) % Constants::Fractal::HOTPATH_INTERRUPT_CHECK_INTERVAL == 0 &&
                state.interruptRequested())
                return;
        }

        // refine the result
        if (iteration >= hnreMaxIteration && currDistance2 <= bailout2) {
            accIteration = maxIteration;
        }else if (candidate) {
            dz = candidate->z;
            accIteration += dex(candidate->iteration) * data.hnreTarget->prevMergedPeriod;
        } else {
            assert(prevDistance2 <= bailout2 && currDistance2 >= bailout2);
            const double prevDistance = std::sqrt(prevDistance2);
            const double currDistance = std::sqrt(currDistance2);
            const double inc = ptbSettings.smoothIteration
                                       ? FrtDecimalizeIterationMethodUtil::getExteriorDoubleValueIterationRatio(
                                                 prevDistance, currDistance, generalSettings.bailout)
                                       : 0;
            accIteration += dex(iteration + inc);
        }
    }
} // namespace merutilm::rff2
