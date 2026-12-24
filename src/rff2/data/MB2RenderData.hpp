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

        explicit MB2RenderDataBase(ParallelRenderState &state, FractalSettings frt, bool computeShaderUsed,
                                   CachedMemoryPool &buffer, dex dcMax) :
            state(state), fractalSettings(std::move(frt)), computeShaderUsed(computeShaderUsed), buffer(buffer), dcMax(dcMax) {}

        virtual ~MB2RenderDataBase() = default;

        [[nodiscard]] virtual ReferenceDataBase *getReference() const = 0;
        [[nodiscard]] virtual MB2PerturbatorBase *getPerturbator() const = 0;

        virtual RFFResult regenerateApprox(FnListeners::FnCreatingTableW &&fnCreatingTable) = 0;

        virtual RFFResult translate(double logZoom, const FrtPerturbationSettings &ptbSettings,
                               const fixed_point_complex &newCenter) = 0;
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
        perturbator = std::make_unique<MB2Perturbator<Num>>(
                state, fractalSettings.general, fractalSettings.perturbation, fractalSettings.hnre,
                *reference, dynamic_cast<MPAData<Num> &>(*table));
        perturbator->off = offset;
        return RFFResults::SUCCESS;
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
    void MB2RenderData<Num>::applyAutoMaxIteration() {
        auto &ptbSettings = fractalSettings.perturbation;
        if (ptbSettings.autoMaxIteration) {
            ptbSettings.logMaxIteration =
                    std::max(ptbSettings.logMaxIteration,
                             rff_math::log10(reference->hnreMergedPeriod() * dex(ptbSettings.autoIterationMultiplier)));
        }
    }

    using FloatMB2RenderData = MB2RenderData<float>;
    using DoubleMB2RenderData = MB2RenderData<double>;

    using FexMB2RenderData = MB2RenderData<fex>;
    using DexMB2RenderData = MB2RenderData<dex>;

} // namespace merutilm::rff2
