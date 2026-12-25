//
// Created by Merutilm on 2026-05-13.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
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
        dex dcMax;
        complex<dex> offset = complex<dex>::ZERO; // the current center from the reference

        // HNRE loop, empty if the rows are not repeated
        std::vector<size_t> loopChains;
        std::vector<dex> loopPeriods;
        std::vector<dex> loopDcMax;
        HNREPeriodMat loopPeriodMat;
        std::vector<complex<dex>> loopOffs;
        complex<dex> loopScale = complex<dex>::ONE;

        explicit MB2RenderDataBase(ParallelRenderState &state, FractalSettings frt, bool computeShaderUsed,
                                   CachedMemoryPool &buffer, dex dcMax) :
            state(state), fractalSettings(std::move(frt)), computeShaderUsed(computeShaderUsed), buffer(buffer), dcMax(dcMax) {}

        virtual ~MB2RenderDataBase() = default;

        [[nodiscard]] virtual ReferenceDataBase *getReference() const = 0;
        [[nodiscard]] virtual MB2PerturbatorBase *getPerturbator() const = 0;

        virtual RFFResult regenerateApprox(FnListeners::FnCreatingTableW &&fnCreatingTable) = 0;

        virtual RFFResult translate(double logZoom, const FrtPerturbationSettings &ptbSettings,
                               const fixed_point_complex &newCenter) = 0;

        /**
         * Same as translate(), but the captured rows are repeated. The reference is not generated, and the table is
         * generated only at the first time.
         */
        virtual RFFResult zoomLoop(double logZoom, dex viewDcMax, const FrtPerturbationSettings &ptbSettings,
                                   FnListeners::FnCreatingTableW &&fnCreatingTable) = 0;

        /** The rows are not repeated anymore. The table must be generated again by regenerateApprox(). */
        virtual void removeLoop() = 0;

        /** The index of the chain which starts each level used by the pixels. */
        [[nodiscard]] const std::vector<size_t> &getLevelChains() const {
            return loopChains.empty() ? getReference()->levelRowStartChainIndices : loopChains;
        }

        /** The periods of getLevelChains(). */
        [[nodiscard]] const HNREPeriodMat &getPeriodMat() const {
            return loopChains.empty() ? getReference()->periodMat : loopPeriodMat;
        }

        /** The entire period of the highest level. */
        [[nodiscard]] dex getMergedPeriod() const {
            return loopChains.empty() ? getReference()->hnreMergedPeriod() : loopPeriods.back();
        }

        /** Whether the captured rows can be repeated. The end of them must be the nucleus. */
        [[nodiscard]] bool isLoopAvailable() const {
            const ReferenceDataBase &reference = *getReference();
            const size_t count = fractalSettings.hnre.hnrePeriodRequests.levels();

            // the reference must be a simple chain, so the level never went down
            return count > 0 && reference.hnreCount() > count && reference.chainCount() == reference.hnreCount() &&
                   reference.periodMat.isDiagonal() && calcLogZoomPerLoop() > 0 &&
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

        RFFResult zoomLoop(double logZoom, dex viewDcMax, const FrtPerturbationSettings &ptbSettings,
                           FnListeners::FnCreatingTableW &&fnCreatingTable) override;

        void removeLoop() override;

        void applyAutoMaxIteration();

    private:
        void createPerturbator();

        void connectLoop(dex viewDcMax);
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
        MB2MPAGenerator generator(state, *reference, buffer, fractalSettings.general, fractalSettings.mpa,
                                                computeShaderUsed, std::move(fnCreatingTable));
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

    template<Number Num>
    RFFResult MB2RenderData<Num>::zoomLoop(const double logZoom, const dex viewDcMax,
                                           const FrtPerturbationSettings &ptbSettings,
                                           FnListeners::FnCreatingTableW &&fnCreatingTable) {
        if (!reference)
            return RFFResults::ERROR_NULL;

        const bool tableRequired = loopChains.empty() || !perturbator;
        perturbator = nullptr; // it refers to the previous rows
        connectLoop(viewDcMax);

        fractalSettings.perturbation = ptbSettings;
        fractalSettings.general.logZoom = logZoom;
        applyAutoMaxIteration();

        if (tableRequired) {
            // any row can be the highest level, so the table must be available for all of them
            for (HNREReferenceChain<Num> &chain: reference->hnreReferenceChains) {
                chain.dcMaxAdjusted = static_cast<Num>(rff_math::exp10(Constants::Fractal::HNRE_LOOP_LOG_MAX_RADIUS));
            }
            return regenerateApprox(std::move(fnCreatingTable));
        }

        createPerturbator();
        return RFFResults::SUCCESS;
    }

    /**
     * Connects the last captured row to the first one, so (row) = (level) % (the number of the captured rows).
     * The center does not move after a loop, and only the levels required by the current view are contained.
     */
    template<Number Num>
    void MB2RenderData<Num>::connectLoop(const dex viewDcMax) {
        const size_t count = fractalSettings.hnre.hnrePeriodRequests.levels();
        const dex maxRadius = rff_math::exp10(Constants::Fractal::HNRE_LOOP_LOG_MAX_RADIUS);
        const auto getPeriod = [this, count](const size_t level) {
            return reference->periodMat.getLevelPeriod(level % count).back();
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

        // the highest level which contains the whole view
        size_t top = 0;
        loopScale = complex<dex>::ONE;
        for (complex<dex> next = reference->hnreData(0).dcTransform; next.norm() * viewDcMax <= maxRadius;
             next = (next * reference->hnreData(top % count).dcTransform).try_normalized_value()) {
            loopScale = next;
            ++top;
        }

        // the iterations of the lower levels are too small to be visible
        size_t bottom = top;
        for (double digits = 0; bottom > 0 && digits < Constants::Fractal::HNRE_LOOP_LOG_PRECISION; --bottom) {
            digits += std::log10(static_cast<double>(getPeriod(bottom - 1)));
        }

        std::vector<itt::ref> omittedPeriods(bottom);
        for (size_t i = 0; i < bottom; ++i) {
            omittedPeriods[i] = getPeriod(i);
        }
        loopPeriodMat = HNREPeriodMat(std::move(omittedPeriods));
        loopChains.clear();
        loopPeriods.clear();
        loopOffs.clear();

        dex period = loopPeriodMat.getUnit();
        for (size_t i = bottom; i <= top; ++i) {
            period = rff_math::try_normalized_value(period * dex(static_cast<double>(getPeriod(i))));
            loopPeriodMat.getLevelPeriod(loopPeriodMat.appendNew()).back() = getPeriod(i);
            loopOffs.push_back(centers[i % count]);
            loopChains.push_back(reference->levelRowStartChainIndices[i % count]);
            loopPeriods.push_back(period);
        }

        dex radius = loopScale.norm() * viewDcMax;
        loopDcMax.resize(loopChains.size());
        for (size_t i = loopChains.size(); i > 0; --i) {
            if (i < loopChains.size())
                radius /= reference->hnreReferenceChains[loopChains[i - 1]].dcTransform.norm();

            loopDcMax[i - 1] = rff_math::try_normalized_value(radius);
        }
    }

    template<Number Num>
    void MB2RenderData<Num>::removeLoop() {
        perturbator = nullptr;
        loopChains.clear();
        loopPeriods.clear();
        loopDcMax.clear();
        loopOffs.clear();
        loopScale = complex<dex>::ONE;

        for (HNREReferenceChain<Num> &chain: reference->hnreReferenceChains) {
            chain.dcMaxAdjusted = static_cast<Num>(reference->hnreData(chain.levelRow).levelDcMax);
        }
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
