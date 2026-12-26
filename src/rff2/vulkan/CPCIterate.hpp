//
// Created by Merutilm on 8/24/26.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once

#include "../algorithm/MB2Perturbator.h"
#include "../data/CachedPodVector.hpp"
#include "../data/ComputeShaderBatchStagingData.hpp"
#include "../settings/FractalSettings.h"
#include "../settings/RenderSettings.h"
#include "desc/SharedDescriptorTemplate.hpp"
#include "vulkan-helper/engine/configurator/ComputePipelineConfigurator.hpp"
#include "vulkan-helper/engine/executor/ScopedNewCommandBufferExecutor.hpp"
#include "vulkan-helper/util/BufferImageContextUtils.hpp"

namespace merutilm::rff2 {

    /** @tparam Mode the shader and the state of a pixel depend on this. */
    template<Number Num, ComputeShaderHNREMode Mode = ComputeShaderHNREMode::NONE>
    struct CPCIterate final : public vkh::ComputePipelineConfigurator {

        static constexpr bool HNRE = Mode != ComputeShaderHNREMode::NONE;
        static constexpr uint32_t SET_ITERATION = 0;

        using BatchStagingData = ComputeShaderBatchStagingData<Num, Mode>;

        static constexpr uint32_t SET_RENDER_META = 1;
        static constexpr uint32_t BINDING_RM_SSBO = 0;
        static constexpr uint32_t TARGET_RM_LOG_MAX_ITERATION = 0;
        static constexpr uint32_t TARGET_RM_MAX_REF_ITERATION = 1;
        static constexpr uint32_t TARGET_RM_LOG_ZOOM = 2;
        static constexpr uint32_t TARGET_RM_BAILOUT = 3;
        static constexpr uint32_t TARGET_RM_CLARITY_MULTIPLIER = 4;
        static constexpr uint32_t TARGET_RM_SMOOTH_ITERATION = 5;
        static constexpr uint32_t TARGET_RM_OFFSET = 6;
        static constexpr uint32_t TARGET_RM_ORBIT = 7;

        static constexpr uint32_t BINDING_RM_TABLE_INFO_UBO = 1;
        static constexpr uint32_t TARGET_RM_TABLE_LEN = 0;

        static constexpr uint32_t BINDING_RM_TABLE_DATA_SSBO = 2;
        static constexpr uint32_t TARGET_RM_TABLE_DATA = 0;

        static constexpr uint32_t BINDING_RM_MAPPER_SSBO = 3;
        static constexpr uint32_t TARGET_RM_MAPPER_LEN = 0;
        static constexpr uint32_t TARGET_RM_MAPPER_DATA = 1;

        static constexpr uint32_t BINDING_RM_BATCH_INFO_UBO = 4;
        static constexpr uint32_t TARGET_RM_BATCH_SIZE = 0;

        static constexpr uint32_t BINDING_RM_BATCH_SSBO = 5;
        static constexpr uint32_t TARGET_RM_BATCH_STAGING_DATA = 0;

        static constexpr uint32_t BINDING_RM_HNRE_SSBO = 6;
        static constexpr uint32_t TARGET_RM_HNRE_MAX_ITERATION = 0;
        static constexpr uint32_t TARGET_RM_HNRE_RADIUS_THRESHOLD = 1;
        static constexpr uint32_t TARGET_RM_HNRE_LEVEL_COUNT = 2;
        static constexpr uint32_t TARGET_RM_HNRE_LEVELS = 3;

        static constexpr uint32_t BINDING_RM_HNRE_CHAIN_SSBO = 7;
        static constexpr uint32_t TARGET_RM_HNRE_CHAINS = 0;

        static constexpr uint32_t BINDING_RM_HNRE_RAW_ITERATION_SSBO = 8;


        static constexpr uint32_t SET_BATCH_RESULT = 2;


        static constexpr uint32_t SPECIALIZATION_MPA_MODE = 0;


        explicit CPCIterate(vkh::Engine &engine, vkh::WindowContext &wc) :
            ComputePipelineConfigurator(engine, wc, getShaderName()) {}

        void updateQueue(vkh::DescriptorUpdateQueue &queue, uint32_t frameIndex) override;

        void pipelineInitialized() override;

        void renderContextRefreshed() override;

        vkh::PipelineSpecialization createSpecializationInfo() override;

        /** Releases the memory of the reference and the pixels. It must be called if the other pipeline is used. */
        void clearMeta(vkh::CommandPool &commandPool) const;

        void resizeWriteBuffer(vkh::CommandPool &commandPool, uint32_t width, uint32_t height) const;

        void setMeta(const FractalSettings &frt, const RenderSettings &render, const ReferenceData<Num> &reference,
                     complex<Num> offset, double logMaxIteration, CachedPodVector &mpTableData,
                     CachedPodVector &mapperData, vkh::CommandPool &commandPool) const;

        void setHNREMeta(const FractalSettings &frt, const RenderSettings &render,
                         const MB2Perturbator<Num> &perturbator, const vkh::BufferContext &rawIterationBuffer,
                         vkh::CommandPool &commandPool) const
            requires HNRE;

        void clearWriteBuffer(vkh::CommandPool &commandPool) const;

        void setBatchSize(uint32_t batchSize) const;

        void setMPAIgnore(bool ignore);

        [[nodiscard]] static const char *getShaderName() {
            constexpr bool FEX = std::is_same_v<Num, fex>;
            switch (Mode) {
                using enum ComputeShaderHNREMode;
                case SPECIAL:
                    return FEX ? "vk_iterate_hnre_fex.comp" : "vk_iterate_hnre.comp";
                case GENERAL:
                    return FEX ? "vk_iterate_hnre_general_fex.comp" : "vk_iterate_hnre_general.comp";
                default:
                    return FEX ? "vk_iterate_fex.comp" : "vk_iterate.comp";
            }
        }

    protected:
        void configurePushConstant(vkh::PipelineLayoutManager &pipelineLayoutManager) override;
        void configureDescriptors(std::vector<vkh::Descriptor *> &descriptors) override;
    };

    template<Number Num, ComputeShaderHNREMode Mode>
    void CPCIterate<Num, Mode>::updateQueue(vkh::DescriptorUpdateQueue &queue, uint32_t frameIndex) {}

    template<Number Num, ComputeShaderHNREMode Mode>
    void CPCIterate<Num, Mode>::pipelineInitialized() {
        auto &desc = getDescriptor(SET_RENDER_META);
        writeDescriptorMF([&desc](vkh::DescriptorUpdateQueue &queue, const uint32_t frameIndex) {
            desc.queue(queue, frameIndex, {}, {BINDING_RM_BATCH_INFO_UBO, BINDING_RM_TABLE_INFO_UBO});
        });
    }

    template<Number Num, ComputeShaderHNREMode Mode>
    void CPCIterate<Num, Mode>::renderContextRefreshed() {
        // noop
    }
    template<Number Num, ComputeShaderHNREMode Mode>
    vkh::PipelineSpecialization CPCIterate<Num, Mode>::createSpecializationInfo() {
        vkh::PipelineSpecialization specialization(2);
        specialization.appendEntry(SPECIALIZATION_MPA_MODE, std::vector{0, 1});
        return specialization;
    }
    template<Number Num, ComputeShaderHNREMode Mode>
    void CPCIterate<Num, Mode>::clearMeta(vkh::CommandPool &commandPool) const {
        using namespace SharedDescriptorTemplate;
        auto &desc = getDescriptor(SET_RENDER_META);
        auto &rmSSBO = desc.template get<vkh::ShaderStorage>(0, BINDING_RM_SSBO);
        auto &rmSSBOHost = rmSSBO.getHostObject();
        rmSSBOHost.template resizeArray<complex<Num>>(TARGET_RM_ORBIT, 0);
        rmSSBO.reloadBuffer();
        rmSSBO.update();
        vkh::BufferImageContextUtils::localize(commandPool, rmSSBO.getBufferContext());

        writeDescriptorMF([&desc](vkh::DescriptorUpdateQueue &queue, const uint32_t frameIndex) {
            desc.queue(queue, frameIndex, {}, {BINDING_RM_SSBO});
        });
        resizeWriteBuffer(commandPool, 1, 1);
    }


    template<Number Num, ComputeShaderHNREMode Mode>
    void CPCIterate<Num, Mode>::setMeta(const FractalSettings &frt, const RenderSettings &render,
                                        const ReferenceData<Num> &reference, const complex<Num> offset,
                                        const double logMaxIteration, CachedPodVector &mpTableData,
                                        CachedPodVector &mapperData, vkh::CommandPool &commandPool) const {

        using namespace SharedDescriptorTemplate;
        auto &desc = getDescriptor(SET_RENDER_META);
        auto &rmSSBO = desc.template get<vkh::ShaderStorage>(0, BINDING_RM_SSBO);
        auto &rmTableUBO = desc.template get<vkh::Uniform>(0, BINDING_RM_TABLE_INFO_UBO);
        auto &rmTableExtSSBO = desc.template get<vkh::ExternShaderStorage>(0, BINDING_RM_TABLE_DATA_SSBO);
        auto &rmMapperExtSSBO = desc.template get<vkh::ExternShaderStorage>(0, BINDING_RM_MAPPER_SSBO);

        auto &rmSSBOHost = rmSSBO.getHostObject();
        auto &rmTableUBOHost = rmTableUBO.getHostObject();

        rmSSBOHost.template set<double>(TARGET_RM_LOG_MAX_ITERATION, logMaxIteration);
        rmSSBOHost.template set<uint64_t>(TARGET_RM_MAX_REF_ITERATION, reference.hnreReferenceChains.back().longestPeriod());
        rmSSBOHost.template set<float>(TARGET_RM_LOG_ZOOM, frt.general.logZoom);
        rmSSBOHost.template set<float>(TARGET_RM_BAILOUT, frt.general.bailout);
        rmSSBOHost.template set<float>(TARGET_RM_CLARITY_MULTIPLIER, render.display.clarityMultiplier);
        rmSSBOHost.template set<uint32_t>(TARGET_RM_SMOOTH_ITERATION, frt.perturbation.smoothIteration);
        rmSSBOHost.template set<complex<Num>>(TARGET_RM_OFFSET, static_cast<complex<Num>>(offset));
        if constexpr (HNRE) {
            // all chains are placed consecutively
            std::vector<complex<Num>> orbit;
            orbit.reserve(reference.calcTotalLength());
            for (const HNREReferenceChain<Num> &chain: reference.hnreReferenceChains) {
                const std::vector<complex<Num>> &array = chain.getCompressedArray();
                orbit.insert(orbit.end(), array.begin(), array.end());
            }
            rmSSBOHost.template resizeArray<complex<Num>>(TARGET_RM_ORBIT, orbit.size());
            rmSSBOHost.template set<complex<Num>>(TARGET_RM_ORBIT, orbit.data());
        } else {
            const HNREReferenceChain<Num> &chain = reference.hnreReferenceChains.back();
            rmSSBOHost.template resizeArray<complex<Num>>(TARGET_RM_ORBIT, chain.longestPeriod() + 1);
            rmSSBOHost.template set<complex<Num>>(TARGET_RM_ORBIT, chain.getCompressedArray().data());
        }

        rmTableUBOHost.template set<uint64_t>(TARGET_RM_TABLE_LEN, mpTableData.sizeUsed);
        mpTableData.localize(commandPool);
        mapperData.localize(commandPool);
        rmTableExtSSBO.context = mpTableData.sizeUsed == 0 ? engine.getSharedResource().dummyBuffer : mpTableData.ctx;
        rmMapperExtSSBO.context = mapperData.sizeUsed == 0 ? engine.getSharedResource().dummyBuffer : mapperData.ctx;

        rmSSBO.reloadBuffer();
        rmSSBO.update();
        vkh::BufferImageContextUtils::localize(commandPool, rmSSBO.getBufferContext());

        rmTableUBO.update();


        writeDescriptorMF([&desc](vkh::DescriptorUpdateQueue &queue, const uint32_t frameIndex) {
            desc.queue(queue, frameIndex, {}, {BINDING_RM_SSBO, BINDING_RM_TABLE_DATA_SSBO, BINDING_RM_MAPPER_SSBO});
        });
    }

    template<Number Num, ComputeShaderHNREMode Mode>
    void CPCIterate<Num, Mode>::setHNREMeta(const FractalSettings &frt, const RenderSettings &render,
                                            const MB2Perturbator<Num> &perturbator,
                                            const vkh::BufferContext &rawIterationBuffer,
                                            vkh::CommandPool &commandPool) const
        requires HNRE
    {
        using namespace SharedDescriptorTemplate;
        auto &desc = getDescriptor(SET_RENDER_META);
        auto &rmHNRESSBO = desc.template get<vkh::ShaderStorage>(0, BINDING_RM_HNRE_SSBO);
        auto &rmHNRESSBOHost = rmHNRESSBO.getHostObject();
        auto &rmChainSSBO = desc.template get<vkh::ShaderStorage>(0, BINDING_RM_HNRE_CHAIN_SSBO);
        auto &rmChainSSBOHost = rmChainSSBO.getHostObject();

        const dex pixelSize = dex::ONE / rff_math::exp10(frt.general.logZoom) / dex(render.display.clarityMultiplier);

        std::vector<ComputeShaderHNRELevel<Num>> levels(perturbator.hnreFirstReferenceChainIndices.size());
        const std::vector<complex<dex>> &loopOffs = perturbator.loopOffs;

        // pixel -> the lowest level
        complex<dex> dcTransform = perturbator.loopScale;
        for (size_t i = 0; i + 1 < loopOffs.size(); ++i) {
            dcTransform = (dcTransform / perturbator.levelChain(i).dcTransform).try_normalized_value();
        }

        for (size_t i = 0; i < levels.size(); ++i) {
            const HNREReferenceChain<Num> &chain = perturbator.levelChain(i);
            levels[i] = {.dcScale = static_cast<complex<Num>>(dcTransform * pixelSize),
                         .dcOffset = static_cast<complex<Num>>(loopOffs.empty() ? dcTransform * perturbator.off
                                                                               : loopOffs[i]),
                         .inverseDzTransform = static_cast<complex<Num>>(complex<dex>::ONE / chain.dzTransform),
                         .dzTransform = static_cast<complex<Num>>(chain.dzTransform),
                         .stepPeriod = perturbator.stepPeriod(i),
                         .maxIteration = perturbator.levelMaxIterations[i],
                         .radius2 = static_cast<float>(std::min(perturbator.levelRadius2[i],
                                                                Constants::Render::COMPUTE_SHADER_MAX_LEVEL_RADIUS2)),
                         .firstReferenceChainIndex =
                                 static_cast<uint32_t>(perturbator.hnreFirstReferenceChainIndices[i])};
            dcTransform = (dcTransform * chain.dcTransform).try_normalized_value();
        }

        std::vector<ComputeShaderHNREChain> chains;
        uint32_t orbitOffset = 0;
        for (const HNREMPAData<Num> &mpa: perturbator.mpa.originalHNREList) {
            const HNREReferenceChain<Num> &chain = *mpa.hnreTarget;
            chains.push_back({.maxRefIteration = static_cast<uint32_t>(chain.longestPeriod()),
                              .orbitOffset = orbitOffset,
                              .tableOffset = static_cast<uint32_t>(mpa.tableOffset),
                              .mapperOffset = static_cast<uint32_t>(mpa.mapperOffset),
                              .tableSize = static_cast<uint32_t>(mpa.tableSize),
                              .levelCol = static_cast<uint32_t>(chain.levelCol),
                              .levelRowEndChainIndex = static_cast<uint32_t>(
                                      perturbator.reference.levelRowEndChainIndices(chain.levelRow))});
            orbitOffset += static_cast<uint32_t>(chain.getCompressedArray().size());
        }

        if (!perturbator.mpa.loopedHNREList.empty()) {
            // the same chains as the row of the highest level, but the table of the highest level is different
            const size_t highest = perturbator.hnreFirstReferenceChainIndices.back();
            const size_t end = chains[highest].levelRowEndChainIndex;
            const size_t copiedEnd = chains.size() + end - highest;
            levels.back().firstReferenceChainIndex = static_cast<uint32_t>(chains.size());

            for (size_t i = highest; i < end; ++i) {
                ComputeShaderHNREChain chain = chains[i];
                chain.levelRowEndChainIndex = static_cast<uint32_t>(copiedEnd);
                if (const HNREMPAData<Num> &mpa = perturbator.mpa.loopedHNREList[i]; mpa.hnreTarget) {
                    chain.tableOffset = static_cast<uint32_t>(mpa.tableOffset);
                    chain.mapperOffset = static_cast<uint32_t>(mpa.mapperOffset);
                    chain.tableSize = static_cast<uint32_t>(mpa.tableSize);
                }
                chains.push_back(chain);
            }
        }

        rmHNRESSBOHost.template set<dex>(TARGET_RM_HNRE_MAX_ITERATION, perturbator.maxIteration);
        rmHNRESSBOHost.template set<float>(TARGET_RM_HNRE_RADIUS_THRESHOLD,
                                           static_cast<float>(perturbator.hnreRadiusThreshold));
        rmHNRESSBOHost.template set<uint32_t>(TARGET_RM_HNRE_LEVEL_COUNT, static_cast<uint32_t>(levels.size()));
        rmHNRESSBOHost.template resizeArray<ComputeShaderHNRELevel<Num>>(TARGET_RM_HNRE_LEVELS, levels.size());
        rmHNRESSBOHost.template set<ComputeShaderHNRELevel<Num>>(TARGET_RM_HNRE_LEVELS, levels);
        rmChainSSBOHost.template resizeArray<ComputeShaderHNREChain>(TARGET_RM_HNRE_CHAINS, chains.size());
        rmChainSSBOHost.template set<ComputeShaderHNREChain>(TARGET_RM_HNRE_CHAINS, chains);

        for (vkh::ShaderStorage *ssbo: {&rmHNRESSBO, &rmChainSSBO}) {
            ssbo->reloadBuffer();
            ssbo->update();
            vkh::BufferImageContextUtils::localize(commandPool, ssbo->getBufferContext());
        }

        desc.template get<vkh::ExternShaderStorage>(0, BINDING_RM_HNRE_RAW_ITERATION_SSBO).context =
                rawIterationBuffer.bufferSize == 0 ? engine.getSharedResource().dummyBuffer : rawIterationBuffer;

        writeDescriptorMF([&desc](vkh::DescriptorUpdateQueue &queue, const uint32_t frameIndex) {
            desc.queue(queue, frameIndex, {},
                       {BINDING_RM_HNRE_SSBO, BINDING_RM_HNRE_CHAIN_SSBO, BINDING_RM_HNRE_RAW_ITERATION_SSBO});
        });
    }

    template<Number Num, ComputeShaderHNREMode Mode>
    void CPCIterate<Num, Mode>::resizeWriteBuffer(vkh::CommandPool &commandPool, const uint32_t width, const uint32_t height) const {
        using namespace SharedDescriptorTemplate;

        auto &desc = getDescriptor(SET_RENDER_META);
        auto &rmBatchSSBO = desc.template get<vkh::ShaderStorage>(0, BINDING_RM_BATCH_SSBO);
        auto &rmBatchSSBOHost = rmBatchSSBO.getHostObject();

        if (rmBatchSSBO.getBufferContext().localized &&
            rmBatchSSBOHost.getElementCount(TARGET_RM_BATCH_STAGING_DATA) == width * height)
            return;
        rmBatchSSBOHost.template resizeAndClear<BatchStagingData>(TARGET_RM_BATCH_STAGING_DATA, width * height);

        rmBatchSSBO.reloadBuffer();
        rmBatchSSBO.update();
        vkh::BufferImageContextUtils::localize(commandPool, rmBatchSSBO.getBufferContext());

        writeDescriptorMF([&desc](vkh::DescriptorUpdateQueue &queue, const uint32_t frameIndex) {
            desc.queue(queue, frameIndex, {}, {BINDING_RM_BATCH_SSBO});
        });
    }


    template<Number Num, ComputeShaderHNREMode Mode>
    void CPCIterate<Num, Mode>::clearWriteBuffer(vkh::CommandPool &commandPool) const {
        auto &desc = getDescriptor(SET_RENDER_META);
        const auto &rmBatchSSBO = desc.template get<vkh::ShaderStorage>(0, BINDING_RM_BATCH_SSBO);
        assert(rmBatchSSBO.getBufferContext().localized);
        // NEW COMMAND BUFFER
        {
            const auto cex = vkh::ScopedNewCommandBufferExecutor(wc.core, commandPool);
            vkh::BufferImageContextUtils::cmdClearBuffer(cex.getCommandBuffer().getCommandBufferHandle(),
                                                         rmBatchSSBO.getBufferContext());
        }
        wc.core.getLogicalDevice().waitDeviceIdle();
    }
    template<Number Num, ComputeShaderHNREMode Mode>
    void CPCIterate<Num, Mode>::setBatchSize(const uint32_t batchSize) const {
        using namespace SharedDescriptorTemplate;
        auto &desc = getDescriptor(SET_RENDER_META);
        auto &rmBatchInfoUBO = desc.template get<vkh::Uniform>(0, BINDING_RM_BATCH_INFO_UBO);
        auto &rmBatchInfoUBOHost = rmBatchInfoUBO.getHostObject();
        rmBatchInfoUBOHost.template set<uint32_t>(TARGET_RM_BATCH_SIZE, batchSize);
        rmBatchInfoUBO.update();
    }
    template<Number Num, ComputeShaderHNREMode Mode>
    void CPCIterate<Num, Mode>::setMPAIgnore(const bool ignore) {
        specializationIndex = ignore ? 1 : 0;
    }

    template<Number Num, ComputeShaderHNREMode Mode>
    void CPCIterate<Num, Mode>::configurePushConstant(vkh::PipelineLayoutManager &pipelineLayoutManager) {
        // noop
    }
    template<Number Num, ComputeShaderHNREMode Mode>
    void CPCIterate<Num, Mode>::configureDescriptors(std::vector<vkh::Descriptor *> &descriptors) {
        using namespace SharedDescriptorTemplate;

        appendDescriptor<DescRenderMetaIterationVariant>(SET_ITERATION, descriptors);
        vkh::HostDataObjectManager homRm;
        homRm.template reserve<double>(TARGET_RM_LOG_MAX_ITERATION);
        homRm.template reserve<uint64_t>(TARGET_RM_MAX_REF_ITERATION);
        homRm.template reserve<float>(TARGET_RM_LOG_ZOOM);
        homRm.template reserve<float>(TARGET_RM_BAILOUT);
        homRm.template reserve<float>(TARGET_RM_CLARITY_MULTIPLIER);
        homRm.template reserve<uint32_t>(TARGET_RM_SMOOTH_ITERATION);
        homRm.template reserve<complex<Num>>(TARGET_RM_OFFSET);
        homRm.template reserveArray<complex<Num>>(TARGET_RM_ORBIT, 0);

        vkh::HostDataObjectManager homRmTableInfo;
        homRmTableInfo.template reserve<uint64_t>(TARGET_RM_TABLE_LEN);

        vkh::HostDataObjectManager homRmBatchInfo;
        homRmBatchInfo.template reserve<uint32_t>(TARGET_RM_BATCH_SIZE);

        vkh::HostDataObjectManager homRmBatch;
        homRmBatch.template reserveArray<BatchStagingData>(TARGET_RM_BATCH_STAGING_DATA, 1);


        auto rmSSBO = std::make_unique<vkh::ShaderStorage>(wc.core, std::move(homRm),
                                                           vkh::BufferLocalization::UNIDIRECTIONAL, false);
        auto rmTableUBO = std::make_unique<vkh::Uniform>(wc.core, std::move(homRmTableInfo),
                                                         vkh::BufferLocalization::UNIDIRECTIONAL, false);
        auto rmTableExtSSBO = std::make_unique<vkh::ExternShaderStorage>(engine.getSharedResource().dummyBuffer);
        auto rmMapperExtSSBO = std::make_unique<vkh::ExternShaderStorage>(engine.getSharedResource().dummyBuffer);

        auto rmBatchInfoUBO = std::make_unique<vkh::Uniform>(wc.core, std::move(homRmBatchInfo),
                                                             vkh::BufferLocalization::UNIDIRECTIONAL, false);
        auto rmBatchSSBO = std::make_unique<vkh::ShaderStorage>(wc.core, std::move(homRmBatch),
                                                                vkh::BufferLocalization::UNIDIRECTIONAL, false);


        vkh::DescriptorManager descManagerRenderMeta;
        descManagerRenderMeta.appendSSBO(BINDING_RM_SSBO, VK_SHADER_STAGE_COMPUTE_BIT, std::move(rmSSBO));
        descManagerRenderMeta.appendUBO(BINDING_RM_TABLE_INFO_UBO, VK_SHADER_STAGE_COMPUTE_BIT, std::move(rmTableUBO));
        descManagerRenderMeta.appendExternSSBO(BINDING_RM_TABLE_DATA_SSBO, VK_SHADER_STAGE_COMPUTE_BIT,
                                               std::move(rmTableExtSSBO));
        descManagerRenderMeta.appendExternSSBO(BINDING_RM_MAPPER_SSBO, VK_SHADER_STAGE_COMPUTE_BIT, std::move(rmMapperExtSSBO));
        descManagerRenderMeta.appendUBO(BINDING_RM_BATCH_INFO_UBO, VK_SHADER_STAGE_COMPUTE_BIT,
                                        std::move(rmBatchInfoUBO));
        descManagerRenderMeta.appendSSBO(BINDING_RM_BATCH_SSBO, VK_SHADER_STAGE_COMPUTE_BIT, std::move(rmBatchSSBO));

        if constexpr (HNRE) {
            vkh::HostDataObjectManager homRmHNRE;
            homRmHNRE.template reserve<dex>(TARGET_RM_HNRE_MAX_ITERATION);
            homRmHNRE.template reserve<float>(TARGET_RM_HNRE_RADIUS_THRESHOLD);
            homRmHNRE.template reserve<uint32_t>(TARGET_RM_HNRE_LEVEL_COUNT);
            homRmHNRE.template reserveArray<ComputeShaderHNRELevel<Num>>(TARGET_RM_HNRE_LEVELS, 0);
            auto rmHNRESSBO = std::make_unique<vkh::ShaderStorage>(wc.core, std::move(homRmHNRE),
                                                                   vkh::BufferLocalization::UNIDIRECTIONAL, false);
            descManagerRenderMeta.appendSSBO(BINDING_RM_HNRE_SSBO, VK_SHADER_STAGE_COMPUTE_BIT, std::move(rmHNRESSBO));

            vkh::HostDataObjectManager homRmChain;
            homRmChain.template reserveArray<ComputeShaderHNREChain>(TARGET_RM_HNRE_CHAINS, 1);
            auto rmChainSSBO = std::make_unique<vkh::ShaderStorage>(wc.core, std::move(homRmChain),
                                                                      vkh::BufferLocalization::UNIDIRECTIONAL, false);
            descManagerRenderMeta.appendSSBO(BINDING_RM_HNRE_CHAIN_SSBO, VK_SHADER_STAGE_COMPUTE_BIT,
                                             std::move(rmChainSSBO));
            descManagerRenderMeta.appendExternSSBO(
                    BINDING_RM_HNRE_RAW_ITERATION_SSBO, VK_SHADER_STAGE_COMPUTE_BIT,
                    std::make_unique<vkh::ExternShaderStorage>(engine.getSharedResource().dummyBuffer));
        }

        appendUniqueDescriptor(SET_RENDER_META, descriptors, std::move(descManagerRenderMeta));
        appendDescriptor<DescBatchResult>(SET_BATCH_RESULT, descriptors);
    }

} // namespace merutilm::rff2
