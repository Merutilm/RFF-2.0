//
// Created by Merutilm on 2026-05-13.
//

#pragma once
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
        ApproxTableBuffer &buffer;
        dex dcMax;

        explicit MB2RenderDataBase(ParallelRenderState &state, FractalSettings frt, bool computeShaderUsed,
                                   ApproxTableBuffer &buffer, dex dcMax) :
            state(state), fractalSettings(std::move(frt)), computeShaderUsed(computeShaderUsed), buffer(buffer),
            dcMax(dcMax) {}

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

        template<FnListeners::FnRefCalc FnRefCalc, FnListeners::FnCreatingTable FnCreatingTable,
                 FnListeners::FnLocate FnLocate>
        static RFFResult createRenderData(ParallelRenderState &state, const FractalSettings &frt,
                                          bool computeShaderUsed, ApproxTableBuffer &buffer, dex dcMax, int64_t exp10,
                                          uint64_t refInitialCapacity, FnRefCalc &&fnRefCalc,
                                          FnCreatingTable &&fnCreatingTable,
                                          FnLocate &&fnLocate,
                                          std::unique_ptr<MB2RenderDataBase> &result);

        RFFResult regenerateApprox(FnListeners::FnCreatingTableW &&fnCreatingTable) override;

        [[nodiscard]] ReferenceDataBase *getReference() const override { return reference.get(); }

        [[nodiscard]] MB2Perturbator<Num> *getPerturbator() const override { return perturbator.get(); }

        [[nodiscard]] RFFResult translate(double logZoom, const FrtPerturbationSettings &ptbSettings,
                                          const fixed_point_complex &newCenter) override;

        void applyAutoMaxIteration();
    };


    template<Number Num>
    template<FnListeners::FnRefCalc FnRefCalc, FnListeners::FnCreatingTable FnCreatingTable,
             FnListeners::FnLocate FnLocate>
    RFFResult MB2RenderData<Num>::createRenderData(ParallelRenderState &state, const FractalSettings &frt,
                                                   const bool computeShaderUsed, ApproxTableBuffer &buffer,
                                                   const dex dcMax, const int64_t exp10,
                                                   const uint64_t refInitialCapacity, FnRefCalc &&fnRefCalc,
                                                   FnCreatingTable &&fnCreatingTable, FnLocate &&fnLocate,
                                                   std::unique_ptr<MB2RenderDataBase> &result) {
        result = std::make_unique<MB2RenderData>(state, frt, computeShaderUsed, buffer, dcMax);
        MB2RenderData &instance = dynamic_cast<MB2RenderData &>(*result);
        MB2ReferenceGenerator<Num, FnRefCalc, FnLocate> generator(state, frt.general, frt.reference, exp10, refInitialCapacity,
                                                        dcMax, frt.reference.hnrePeriodRequests, std::move(fnRefCalc), std::move(fnLocate));

        if (const RFFResult r = generator.generate(); r != RFFResult::SUCCESS)
            return r;

        instance.reference = std::move(generator).extract();
        instance.applyAutoMaxIteration();

        return instance.regenerateApprox(std::move(fnCreatingTable));
    }

    template<Number Num>
    RFFResult MB2RenderData<Num>::regenerateApprox(FnListeners::FnCreatingTableW &&fnCreatingTable) {
        if (!reference)
            return RFFResult::ERROR_NULL;

        MB2MPAGenerator generator(state, *reference, buffer, fractalSettings.general, fractalSettings.mpa,
                                  computeShaderUsed, std::move(fnCreatingTable));
        generator.generate();
        table = std::move(generator).extract();
        complex<dex> off = perturbator ? perturbator->off : complex<dex>::ZERO;
        perturbator =
                std::make_unique<MB2Perturbator<Num>>(state, fractalSettings.general, fractalSettings.perturbation,
                                                      *reference, dynamic_cast<MPAData<Num> &>(*table));
        perturbator->off = off;
        return state.interruptRequested() ? RFFResult::TERMINATED : RFFResult::SUCCESS;
    }


    template<Number Num>
    RFFResult MB2RenderData<Num>::translate(const double logZoom, const FrtPerturbationSettings &ptbSettings,
                                            const fixed_point_complex &newCenter) {
        if (!reference || !perturbator || !table) {
            // try to use incomplete reference
            return RFFResult::ERROR_NULL;
        }


        const int64_t exp10 = Perturbator::getExp10WithSettings(reference->refSettings, logZoom);
        fixed_point_complex center = newCenter.create_variant(exp10);
        const fixed_point_complex refCenter = reference->c.create_variant(exp10);
        fixed_point_complex::sub(center, center, refCenter);

        perturbator->off = {static_cast<dex>(center.get_real()), static_cast<dex>(center.get_imag())};

        fractalSettings.perturbation = ptbSettings;
        fractalSettings.general.logZoom = logZoom;

        applyAutoMaxIteration();
        return RFFResult::SUCCESS;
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
