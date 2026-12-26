//
// Created by Merutilm on 2026-05-13.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <algorithm>
#include <functional>
#include <memory>
#include <utility>

#include "../algorithm/MB2Perturbator.h"
#include "../algorithm/MB2ReferenceGenerator.hpp"
#include "../algorithm/RFFResult.hpp"
#include "../app/FnListeners.hpp"
#include "../settings/FractalSettings.h"
#include "ReferenceData.hpp"
namespace merutilm::rff2 {

    struct MB2RenderDataBase {

        ParallelRenderState &state;
        FractalSettings fractalSettings;
        bool computeShaderUsed;
        CachedMemoryPool &buffer;
        dex dcMax; // the radius of the view when the table is generated
        complex<dex> offset = complex<dex>::ZERO; // the current center from the reference

        // HNRE loop, empty if the rows are not repeated
        std::vector<size_t> loopChains;
        std::vector<dex> loopPeriods;
        std::vector<dex> loopDcMax;
        itt::ref loopHighestPeriod = 0; // steps of the highest level which are required by the current view
        HNREPeriodMat loopPeriodMat;
        std::vector<complex<dex>> loopOffs;
        complex<dex> loopScale = complex<dex>::ONE;

        explicit MB2RenderDataBase(ParallelRenderState &state, FractalSettings frt, bool computeShaderUsed,
                                   CachedMemoryPool &buffer, dex dcMax) :
            state(state), fractalSettings(std::move(frt)), computeShaderUsed(computeShaderUsed), buffer(buffer), dcMax(dcMax) {}

        virtual ~MB2RenderDataBase() = default;

        [[nodiscard]] virtual ReferenceDataBase *getReference() const = 0;
        [[nodiscard]] virtual MB2PerturbatorBase *getPerturbator() const = 0;

        /**
         * Generates the table again. If the location is locked for the HNRE loop, the captured rows are repeated for
         * the current zoom and dcMax before that. Otherwise, the repeated rows are removed.
         */
        virtual RFFResult regenerateApprox(FnListeners::FnCreatingTableW &&fnCreatingTable) = 0;

        virtual RFFResult translate(double logZoom, const FrtPerturbationSettings &ptbSettings,
                               const fixed_point_complex &newCenter) = 0;

        /** The index of the chain which starts each level used by the pixels. */
        [[nodiscard]] const std::vector<size_t> &getLevelChains() const {
            return loopChains.empty() ? getReference()->levelRowStartChainIndices : loopChains;
        }

        /** Whether the pixels use only one level, so HNRE is not required. */
        [[nodiscard]] bool isSingleLevel() const { return getReference()->hnreCount() == 1 && loopChains.empty(); }

        /** The periods of getLevelChains(). */
        [[nodiscard]] const HNREPeriodMat &getPeriodMat() const {
            return loopChains.empty() ? getReference()->periodMat : loopPeriodMat;
        }

        /** The entire period of the highest level, or the shorter one if it is enough for the current view. */
        [[nodiscard]] dex getMergedPeriod() const {
            if (loopChains.empty())
                return getReference()->hnreMergedPeriod();

            const itt::ref period = loopPeriodMat.getLevelPeriod(loopChains.size() - 1).back();
            if (loopHighestPeriod >= period)
                return loopPeriods.back();

            const dex step = loopChains.size() == 1 ? loopPeriodMat.getUnit() : loopPeriods[loopChains.size() - 2];
            return rff_math::try_normalized_value(step * dex(static_cast<double>(loopHighestPeriod)));
        }

        /** Whether the captured rows can be repeated. The end of them must be the nucleus. */
        [[nodiscard]] bool isLoopAvailable() const {
            const ReferenceDataBase &reference = *getReference();
            const HNREPeriodMat &requests = fractalSettings.hnre.hnrePeriodRequests;
            const size_t count = requests.levels();

            // the last captured period is the highest row if it is not repeated
            if (count == 0 || reference.hnreCount() < count ||
                !std::ranges::equal(reference.periodMat.getLevelPeriod(count - 1), requests.getLevelPeriod(count - 1)))
                return false;

            return calcLogZoomPerLoop() > 0 &&
                   static_cast<complex<dex>>(reference.hnreData(count - 1).nextCInput).norm() <=
                           dex(Constants::Fractal::HNRE_LOOP_MAX_NUCLEUS_OFFSET);
        }

        /** The same image appears again whenever the log zoom is increased by this, but it is rotated. */
        [[nodiscard]] double calcLogZoomPerLoop() const {
            double result = 0;
            for (size_t i = 0; i < fractalSettings.hnre.hnrePeriodRequests.levels(); ++i) {
                result += rff_math::log10(getReference()->hnreData(i).dcTransform.norm());
            }
            return result;
        }
    };

    template<Number Num>
    struct MB2RenderData final : MB2RenderDataBase {

        std::unique_ptr<ReferenceData<Num>> reference;
        std::unique_ptr<MPAData<Num>> table;
        std::unique_ptr<MB2Perturbator<Num>> perturbator;

        using MB2RenderDataBase::MB2RenderDataBase;

        template<FnListeners::FnRefCalc FnRefCalc,
             FnListeners::FnCreatingTable FnCreatingTable>
        /**
         * The data is published after its reference is completed, because the other threads can read it.
         * The previous data is released first, not to keep two references in the memory.
         */
        static RFFResult createRenderData(ParallelRenderState &state, const FractalSettings &frt, bool computeShaderUsed,
                               CachedMemoryPool &buffer, dex dcMax, int64_t exp10, uint64_t refInitialCapacity,
                               FnRefCalc &&fnRefCalc,
                               FnCreatingTable &&fnCreatingTable,
                               const std::function<void(std::shared_ptr<MB2RenderDataBase>)> &fnPublish);

        RFFResult regenerateApprox(FnListeners::FnCreatingTableW &&fnCreatingTable) override;

        [[nodiscard]] ReferenceDataBase *getReference() const override { return reference.get(); }

        [[nodiscard]] MB2Perturbator<Num> *getPerturbator() const override { return perturbator.get(); }

        [[nodiscard]] RFFResult translate(double logZoom, const FrtPerturbationSettings &ptbSettings,
                       const fixed_point_complex &newCenter) override;

        void applyAutoMaxIteration();

    private:
        void createPerturbator();

        void connectLoop();

        void removeLoop();

        [[nodiscard]] itt::ref calcHighestPeriod(const HNREReferenceChain<Num> &chain, Num dcMax) const;
    };


    template<Number Num>
    template<FnListeners::FnRefCalc FnRefCalc,
             FnListeners::FnCreatingTable FnCreatingTable>
    RFFResult MB2RenderData<Num>::createRenderData(ParallelRenderState &state, const FractalSettings &frt, const bool computeShaderUsed,
                               CachedMemoryPool &buffer, const dex dcMax, const int64_t exp10, const uint64_t refInitialCapacity,
                               FnRefCalc &&fnRefCalc,
                               FnCreatingTable &&fnCreatingTable,
                               const std::function<void(std::shared_ptr<MB2RenderDataBase>)> &fnPublish) {
        fnPublish(nullptr);
        const auto instance = std::make_shared<MB2RenderData>(state, frt, computeShaderUsed, buffer, dcMax);
        MB2ReferenceGenerator<Num, FnRefCalc> generator(state, frt.general, frt.reference, exp10, refInitialCapacity,
                                                               dcMax, frt.hnre, std::move(fnRefCalc));

        if (const RFFResult r = generator.generate(); r != RFFResults::SUCCESS) return r;

        instance->reference = std::move(generator).extract();
        instance->applyAutoMaxIteration();
        fnPublish(instance);

        return instance->regenerateApprox(std::move(fnCreatingTable));
    }

    template<Number Num>
    RFFResult MB2RenderData<Num>::regenerateApprox(FnListeners::FnCreatingTableW &&fnCreatingTable) {
        if (!reference) return RFFResults::ERROR_NULL;

        perturbator = nullptr; // the table is overwritten, it cannot be used until it is completed

        if (fractalSettings.hnre.lockLocationForHNRELoop) {
            connectLoop();
            applyAutoMaxIteration();
        } else if (!loopChains.empty()) {
            removeLoop();
        }

        MB2MPAGenerator generator(state, *reference, loopChains, loopDcMax, buffer, fractalSettings.general,
                                                fractalSettings.mpa, computeShaderUsed, std::move(fnCreatingTable));
        generator.generate();
        if (state.interruptRequested()) return RFFResults::CANCELLED;

        table = std::move(generator).extract();
        createPerturbator();
        return RFFResults::SUCCESS;
    }

    template<Number Num>
    void MB2RenderData<Num>::createPerturbator() {
        perturbator = std::make_unique<MB2Perturbator<Num>>(state, fractalSettings.general,
                                                            fractalSettings.perturbation, fractalSettings.hnre,
                                                            *reference, *table, getLevelChains(), getPeriodMat());
        perturbator->off = offset;
        perturbator->loopScale = loopScale;
        perturbator->loopOffs = loopOffs;
        if (!loopChains.empty()) {
            perturbator->levelPeriods = loopPeriods;
            perturbator->levelDcMax = loopDcMax;
            // the highest row can be much longer than the period which is found at the current zoom
            perturbator->levelMaxIterations.back() =
                    std::min(perturbator->levelMaxIterations.back(),
                             static_cast<itt::ptb>(loopHighestPeriod) * fractalSettings.hnre.hnreMaxIterationMultiplier);
        }
    }


    template<Number Num>
    RFFResult MB2RenderData<Num>::translate(const double logZoom, const FrtPerturbationSettings &ptbSettings,
                                       const fixed_point_complex &newCenter) {
        if (!reference || !perturbator || !table) {
            // try to use incomplete reference
            return RFFResults::ERROR_NULL;
        }


        const int64_t exp10 = Perturbator::getExp10WithSettings(reference->refSettings, logZoom);
        fixed_point_complex center = newCenter.create_variant(exp10);
        const fixed_point_complex refCenter = reference->c.create_variant(exp10);
        fixed_point_complex::sub(center, center, refCenter);

        offset = {static_cast<dex>(center.get_real()), static_cast<dex>(center.get_imag())};
        perturbator->off = offset;

        fractalSettings.perturbation = ptbSettings;
        fractalSettings.general.logZoom = logZoom;

        applyAutoMaxIteration();
        return RFFResults::SUCCESS;
    }

    /**
     * Connects the last captured row to the first one, so (row) = (level) % (the number of the captured rows).
     * The center does not move after a loop, and only the levels required by the current view are contained.
     */
    template<Number Num>
    void MB2RenderData<Num>::connectLoop() {
        const size_t count = fractalSettings.hnre.hnrePeriodRequests.levels();
        const dex maxRadius = rff_math::exp10(Constants::Fractal::HNRE_LOOP_LOG_MAX_RADIUS);
        const auto getRow = [this, count](const size_t level) {
            return std::as_const(reference->periodMat).getLevelPeriod(level % count);
        };
        // the lowest level which is used by the row, it is always in the same loop
        const auto getLowestLevel = [this, count, &getRow](const size_t level) {
            const size_t row = level % count;
            const std::span<const itt::ref> periods = getRow(level);
            size_t lowest = std::ranges::find_if(periods, [](const itt::ref v) { return v != 0; }) - periods.begin();

            for (size_t i = reference->levelRowStartChainIndices[row]; i < reference->levelRowEndChainIndices(row); ++i) {
                lowest = std::min(lowest, reference->hnreReferenceChains[i].levelCol);
            }
            return level - row + lowest;
        };

        complex<dex> transform = complex<dex>::ONE;
        for (size_t i = 0; i < count; ++i) {
            transform = (transform * reference->hnreData(i).dcTransform).try_normalized_value();
        }

        // center = center * transform - gap
        const complex<dex> gap = static_cast<complex<dex>>(reference->hnreData(0).inputC) -
                                 static_cast<complex<dex>>(reference->hnreData(count - 1).nextCInput);
        std::vector centers = {(gap / (transform - complex<dex>::ONE)).try_normalized_value()};
        for (size_t i = 1; i < count; ++i) {
            centers.push_back((centers[i - 1] * reference->hnreData(i - 1).dcTransform).try_normalized_value());
        }

        // the highest level which contains the whole view, the loops are found by binary search
        const auto containsView = [this, &maxRadius](const complex<dex> &scale) {
            return scale.norm() * dcMax <= maxRadius;
        };
        std::vector<complex<dex>> loopTransforms; // [i] = 2^i loops
        for (complex<dex> next = transform; containsView(next); next = (next * next).try_normalized_value()) {
            loopTransforms.push_back(next);
        }

        size_t top = 0;
        loopScale = complex<dex>::ONE;
        for (size_t i = loopTransforms.size(); i > 0; --i) {
            const complex<dex> next = (loopScale * loopTransforms[i - 1]).try_normalized_value();
            if (containsView(next)) {
                loopScale = next;
                top += count << (i - 1);
            }
        }

        // the remaining rows, less than a loop
        for (complex<dex> next = (loopScale * reference->hnreData(0).dcTransform).try_normalized_value();
             containsView(next); next = (next * reference->hnreData(top % count).dcTransform).try_normalized_value()) {
            loopScale = next;
            ++top;
        }

        // The pixels which follow the whole row are different from the lowest level of it, because the iterations before
        // that are all the same. From there, the iterations of the lower levels are too small to be visible.
        size_t bottom = getLowestLevel(top);
        for (double digits = 0; bottom > 0 && digits < Constants::Fractal::HNRE_LOOP_LOG_PRECISION; --bottom) {
            digits += std::log10(static_cast<double>(getRow(bottom - 1).back()));
        }

        // but they are required if the remaining rows go down to them
        for (size_t i = top + 1; i > bottom; --i) {
            bottom = std::min(bottom, getLowestLevel(i - 1));
        }

        HNREOmittedPeriods omittedPeriods{.levels = bottom};
        for (size_t i = 0; i < std::min(bottom, count); ++i) {
            omittedPeriods.loop.emplace_back(getRow(i).begin(), getRow(i).end());
        }
        loopPeriodMat = HNREPeriodMat(std::move(omittedPeriods));
        loopChains.clear();
        loopOffs.clear();

        for (size_t i = bottom; i <= top; ++i) {
            // the coefficients of the previous loops and the omitted levels are always 0
            const std::span<const itt::ref> row = getRow(i);
            const std::span<itt::ref> target = loopPeriodMat.getLevelPeriod(loopPeriodMat.appendNew());
            const size_t length = std::min(row.size(), target.size());
            std::ranges::copy(row.last(length), target.last(length).begin());
            loopOffs.push_back(centers[i % count]);
            loopChains.push_back(reference->levelRowStartChainIndices[i % count]);
        }
        loopPeriods = loopPeriodMat.mergedPeriodArray();

        dex radius = loopScale.norm() * dcMax;
        loopDcMax.resize(loopChains.size());
        for (size_t i = loopChains.size(); i > 0; --i) {
            if (i < loopChains.size())
                radius /= reference->hnreReferenceChains[loopChains[i - 1]].dcTransform.norm();

            loopDcMax[i - 1] = rff_math::try_normalized_value(radius);
        }

        loopHighestPeriod = calcHighestPeriod(reference->hnreReferenceChains[loopChains.back()],
                                              static_cast<Num>(loopDcMax.back()));
    }

    /**
     * The captured rows are always completed, but the reference without the loop ends at the shorter period if a
     * Minibrot larger than the captured one is in the view. It finds the same period, see tryUpdateDerivatives() of the
     * reference generator.
     * @param chain the first chain of the highest row
     * @param dcMax the radius of the view in the highest level
     * @return the period, or that of the entire row if it is not found
     */
    template<Number Num>
    itt::ref MB2RenderData<Num>::calcHighestPeriod(const HNREReferenceChain<Num> &chain, const Num dcMax) const {
        const itt::ref length = chain.longestPeriod();
        HNREReferenceView<Num> view = chain.makeReferenceView();
        complex<Num> fpgBn = complex<Num>::ONE;
        bool found = false;
        itt::ref period = 0;

        // highest level approx period fpg
        while (!found && period < length) {
            view.next();
            ++period;

            const complex<Num> z = view.get();
            fpgBn = (fpgBn * z * Num(2) + Num(1)).try_normalized_value();
            found = fpgBn.max() * dcMax > z.norm_sqr();
        }
        return found ? period : loopPeriodMat.getLevelPeriod(loopPeriodMat.levels() - 1).back();
    }

    template<Number Num>
    void MB2RenderData<Num>::removeLoop() {
        loopChains.clear();
        loopPeriods.clear();
        loopDcMax.clear();
        loopHighestPeriod = 0;
        loopOffs.clear();
        loopScale = complex<dex>::ONE;
    }

    template<Number Num>
    void MB2RenderData<Num>::applyAutoMaxIteration() {
        auto &ptbSettings = fractalSettings.perturbation;
        if (ptbSettings.autoMaxIteration) {
            ptbSettings.logMaxIteration =
                    std::max(ptbSettings.logMaxIteration,
                             rff_math::log10(getMergedPeriod() * dex(ptbSettings.autoIterationMultiplier)));
        }
    }

    using FloatMB2RenderData = MB2RenderData<float>;
    using DoubleMB2RenderData = MB2RenderData<double>;

    using FexMB2RenderData = MB2RenderData<fex>;
    using DexMB2RenderData = MB2RenderData<dex>;

} // namespace merutilm::rff2
