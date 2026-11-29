//
// Created by Merutilm on 2025-05-18.
//

#pragma once

#include "../parallel/ParallelRenderState.h"
#include "../settings/FrtGeneralSettings.hpp"
#include "../settings/FrtPerturbationSettings.hpp"
#include "MB2MPAGenerator.hpp"
#include "Perturbator.h"

#include "../parallel/SIMDChunk.hpp"

namespace merutilm::rff2 {


    struct MB2PerturbatorBase : Perturbator {

        ParallelRenderState &state;
        complex<dex> off = complex<dex>::ZERO;

    protected:
        const FrtGeneralSettings &generalSettings;
        const FrtPerturbationSettings &ptbSettings;
        const dex maxIteration = rff_math::exp10(ptbSettings.logMaxIteration);
        const itt::ptb maxIteration0 = static_cast<itt::ptb>(maxIteration);
        const float interiorDetectRadius =
                ptbSettings.interiorDetectRadiusPower == 0 ? 0 : pow(10, -ptbSettings.interiorDetectRadiusPower);
        const double bailout2 = generalSettings.bailout * generalSettings.bailout;
        const double hnreRadiusThreshold = std::pow(10, -ptbSettings.hnreRadiusThresholdPower);

    public:
        MB2PerturbatorBase(ParallelRenderState &state, const FrtGeneralSettings &generalSettings,
                           const FrtPerturbationSettings &ptbSettings) :
            state(state), generalSettings(generalSettings), ptbSettings(ptbSettings) {}

        ~MB2PerturbatorBase() override = default;

        [[nodiscard]] virtual double compute(complex<dex> dc) const noexcept = 0;
    };

    template<Number Num>
    struct MB2Perturbator final : MB2PerturbatorBase {
        static constexpr uint32_t PERIODIC_POINT_HISTORY_LENGTH = 8;
        const ReferenceData<Num> &reference;
        const MPAData<Num> &table;

        explicit MB2Perturbator(ParallelRenderState &state, const FrtGeneralSettings &generalSettings,
                                const FrtPerturbationSettings &ptbSettings, const ReferenceData<Num> &reference,
                                const MPAData<Num> &table) :
            MB2PerturbatorBase(state, generalSettings, ptbSettings), reference(reference), table(table) {}

        ~MB2Perturbator() override = default;

        [[nodiscard]] double compute(complex<dex> dc) const noexcept override;

    private:
        bool innerCardioidTest(const complex<Num> &dc) const;

        [[nodiscard]] bool checkInteriorBasic(const complex<Num> &c, const complex<Num> &dc) const;

        bool checkInteriorAndApply(const complex<Num> &dz, const Num scale, const float interiorDetectRadius,
                                   std::array<complex<Num>, PERIODIC_POINT_HISTORY_LENGTH> &pdz, int &pdzIndex) const;
        void applyMPApproximation(HNREReferenceView<Num> &referenceView, HNREMPAView<Num> &mpaView, complex<Num> &dz,
                                  const complex<Num> &dc, itt::ptb &iteration, itt::ref &refIteration) const;


        static void updateDistance(const complex<Num> &z, double &prevDistance2, double &currDistance2);

        static bool tryRebase(HNREReferenceView<Num> &view, const complex<Num> &z, complex<Num> &dz,
                              itt::ref &refIteration, const itt::ref maxRefIteration);

        static void perturbationStep(HNREReferenceView<Num> &view, complex<Num> &dz, const complex<Num> &dc,
                                     itt::ptb &iteration, itt::ref &refIteration);

        template<bool AbsIterationMode>
        double computeLogIterationInternal(const complex<dex> &dc) const noexcept;

        template<bool AbsIterationMode>
        double hnreComputeLogIterationInternal(complex<dex> dc) const noexcept;

        void iterate(const complex<dex> &dc, double &accIteration, itt::ptb &absIteration) const noexcept;

        template<bool SmallDzRequired>
        void hnreIterate(complex<Num> &dz, const HNREMPAData<Num> &data, const complex<dex> &dc, dex &accIteration,
                         const itt::ptb hnreMaxIteration, itt::ptb &absIteration) const noexcept;
    };

    template<Number Num>
    double MB2Perturbator<Num>::compute(const complex<dex> dc) const noexcept {
        if (table.hnreList.size() == 1) {
            if (ptbSettings.absoluteIterationMode) {
                return computeLogIterationInternal<true>(dc);
            } else {
                return computeLogIterationInternal<false>(dc);
            }
        } else {
            if (ptbSettings.absoluteIterationMode) {
                return hnreComputeLogIterationInternal<true>(dc);
            } else {
                return hnreComputeLogIterationInternal<false>(dc);
            }
        }
    }


    template<Number Num>
    bool MB2Perturbator<Num>::innerCardioidTest(const complex<Num> &dc) const {
        // fast calculation of period-n bulb
        const auto cOff = static_cast<complex<dex>>(dc) - static_cast<complex<dex>>(reference.hnreList.mbNucleusOff);
        const auto cOffSqr = cOff.norm_sqr();
        const auto s = reference.hnreList.scale * 4;
        const auto rot = reference.hnreList.mbRotation;
        const auto cos = rff_math::cos(rot);
        const auto sin = rff_math::sin(rot);

        const auto r2 = s * s * cOffSqr;
        const auto t2 = s * (cOff.re * cos - cOff.im * sin);
        return r2 * r2 < 6 * r2 + 8 * t2 + 3;
    }


    template<Number Num>
    bool MB2Perturbator<Num>::checkInteriorBasic(const complex<Num> &c, const complex<Num> &dc) const {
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
    bool MB2Perturbator<Num>::checkInteriorAndApply(const complex<Num> &dz, const Num scale,
                                                    const float interiorDetectRadius,
                                                    std::array<complex<Num>, PERIODIC_POINT_HISTORY_LENGTH> &pdz,
                                                    int &pdzIndex) const {
        if (interiorDetectRadius == 0)
            return false;

        for (const complex<Num> &pdz0: pdz) {
            Num rad = (pdz0 - dz).max();
            if (rad * rad < scale * interiorDetectRadius) {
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
    template<bool AbsIterationMode>
    double MB2Perturbator<Num>::computeLogIterationInternal(const complex<dex> &dc) const noexcept {
        double iteration = 0;
        itt::ptb absIteration = 0;
        iterate(dc, iteration, absIteration);
        if constexpr (AbsIterationMode) {
            return rff_math::log10(iteration);
        } else {
            return iteration >= maxIteration0 ? ptbSettings.logMaxIteration : rff_math::log10(iteration);
        }
    }


    template<Number Num>
    template<bool AbsIterationMode>
    double MB2Perturbator<Num>::hnreComputeLogIterationInternal(complex<dex> dc) const noexcept {
        complex<Num> dz = complex<Num>::ZERO;
        itt::ptb absIteration = 0;
        dex iteration(0);
        for (size_t i = 0; i < table.hnreList.size() - 1; ++i) {
            dc *= table.hnreList[i].hnreTarget->dcTransform;
        }
        for (size_t i = table.hnreList.size(); i > 0; --i) {
            const HNREMPAData<Num> &data = table.hnreList[i - 1];

            iteration *= static_cast<double>(data.hnreTarget->longestPeriod());

            if (iteration >= maxIteration)
                return AbsIterationMode ? rff_math::log10(static_cast<double>(absIteration))
                                        : ptbSettings.logMaxIteration;


            if (iteration + data.hnreTarget->mergedPeriod * ptbSettings.hnreMaxIterationMultiplier == iteration) {
                for (int j = i - 1; j > 0; --j) {
                    iteration *= dex(table.hnreList[j - 1].hnreTarget->longestPeriod());
                }
                return AbsIterationMode ? rff_math::log10(static_cast<double>(absIteration))
                                        : rff_math::log10(iteration); // precision cutting. no longer available
            }

            const itt::ptb hnreMaxIteration = data.hnreTarget->longestPeriod() * ptbSettings.hnreMaxIterationMultiplier;
            if (i > 1) {
                hnreIterate<true>(dz, data, dc, iteration, hnreMaxIteration, absIteration);
            } else {
                hnreIterate<false>(dz, data, dc, iteration, static_cast<itt::ptb>(maxIteration - iteration),
                                   absIteration);
            }

            iteration.try_normalize();

            if (i > 1) {
                dz /= static_cast<complex<Num>>(table.hnreList[i - 2].hnreTarget->dzTransform);
                dc /= table.hnreList[i - 2].hnreTarget->dcTransform;
            }
        }
        if constexpr (AbsIterationMode) {
            return rff_math::log10(static_cast<double>(absIteration));
        } else {
            return iteration >= maxIteration ? ptbSettings.logMaxIteration : rff_math::log10(iteration);
        }
    }


    template<Number Num>
    void MB2Perturbator<Num>::iterate(const complex<dex> &dc, double &accIteration,
                                      itt::ptb &absIteration) const noexcept {
        if (state.interruptRequested())
            return;

        // field reference
        const HNREMPAData<Num> &data = table.hnreList[0];
        const auto dc0 = static_cast<complex<Num>>(dc + off);
        const Num scale = data.hnreTarget->scale;
        const itt::ref maxRefIteration = data.hnreTarget->longestPeriod();

        // basic interior detection
        HNREReferenceView<Num> referenceView = data.hnreTarget->makeReferenceView();
        std::optional<HNREMPAView<Num>> mpaView = std::nullopt;
        if (data.buffer)
            mpaView.emplace(data.makeMPAView());
        referenceView.next();


        if (checkInteriorBasic(referenceView.get() + dc0, dc0)) {
            accIteration = maxIteration0;
            return;
        }
        referenceView.reset();

        // generate initial iteration and dz
        itt::ptb iteration = 0;
        itt::ref refIteration = 0;

        // init local variables
        std::array<complex<Num>, PERIODIC_POINT_HISTORY_LENGTH> pdz = {};
        int pdzIndex = 0;
        double currDistance2 = 0;
        double prevDistance2 = 0;

        // start!!
        complex<Num> dz = complex<Num>::ZERO;

        for (; currDistance2 <= bailout2 && iteration < maxIteration0; ++absIteration) {

            assert(refIteration < maxRefIteration);
            perturbationStep(referenceView, dz, dc0, iteration, refIteration);

            const complex<Num> z = referenceView.get() + dz;
            if (tryRebase(referenceView, z, dz, refIteration, maxRefIteration) &&
                checkInteriorAndApply(dz, scale, interiorDetectRadius, pdz, pdzIndex)) {
                accIteration = maxIteration0;
                return;
            }

            dz = dz.try_normalized_value();

            updateDistance(z, prevDistance2, currDistance2);

            if (mpaView)
                applyMPApproximation(referenceView, *mpaView, dz, dc0, iteration, refIteration);

            if ((absIteration - 1) % Constants::Fractal::HOTPATH_INTERRUPT_CHECK_INTERVAL == 0 &&
                state.interruptRequested())
                return;
        }

        // refine the result
        const double prevDistance = std::sqrt(prevDistance2);
        const double currDistance = std::sqrt(currDistance2);
        const double inc = ptbSettings.smoothIteration
                                   ? FrtDecimalizeIterationMethodUtil::getExteriorDoubleValueIterationRatio(
                                             prevDistance, currDistance, generalSettings.bailout)
                                   : 0;
        accIteration = iteration + inc;
    }
    template<Number Num>
    template<bool SmallDzRequired>
    void MB2Perturbator<Num>::hnreIterate(complex<Num> &dz, const HNREMPAData<Num> &data, const complex<dex> &dc,
                                          dex &accIteration, const itt::ptb hnreMaxIteration,
                                          itt::ptb &absIteration) const noexcept {
        if (state.interruptRequested())
            return;

        // field reference
        complex<Num> smallZStore = dz;
        itt::ptb smallDzIterationStore = 0;

        const auto dc0 = static_cast<complex<Num>>(dc + off);
        const Num scale = data.hnreTarget->scale;
        const itt::ref maxRefIteration = data.hnreTarget->longestPeriod();

        // basic interior detection
        HNREReferenceView<Num> referenceView = data.hnreTarget->makeReferenceView();
        std::optional<HNREMPAView<Num>> mpaView = std::nullopt;
        if (data.buffer)
            mpaView.emplace(data.makeMPAView());
        referenceView.next();
        if (checkInteriorBasic(referenceView.get() + dc0, dc0)) {
            accIteration = maxIteration;
            return;
        }
        referenceView.reset();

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
            perturbationStep(referenceView, dz, dc0, iteration, refIteration);

            const complex<Num> z = referenceView.get() + dz;
            if (tryRebase(referenceView, z, dz, refIteration, maxRefIteration) &&
                checkInteriorAndApply(dz, scale, interiorDetectRadius, pdz, pdzIndex)) {
                accIteration = maxIteration;
                return;
            }

            dz = dz.try_normalized_value();

            updateDistance(z, prevDistance2, currDistance2);
            if (currDistance2 < hnreRadiusThreshold) {
                smallZStore = z;
                smallDzIterationStore = iteration;
            }

            if (mpaView)
                applyMPApproximation(referenceView, *mpaView, dz, dc0, iteration, refIteration);

            if ((absIteration - 1) % Constants::Fractal::HOTPATH_INTERRUPT_CHECK_INTERVAL == 0 &&
                state.interruptRequested())
                return;
        }

        // refine the result
        if constexpr (SmallDzRequired) {
            dz = smallZStore;
            accIteration += dex(smallDzIterationStore);
        } else {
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
