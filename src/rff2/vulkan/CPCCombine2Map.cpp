//
// Created by Merutilm on 2025-09-06.
// Modified by Claude Opus 5.6 on 2026-12-22.
//

#include "CPCCombine2Map.hpp"

#include "../settings/ShdPaletteSettings.h"
#include "SharedImageContextIndices.hpp"
#include "desc/SharedDescriptorTemplate.hpp"

namespace merutilm::rff2 {
    void CPCCombine2Map::updateQueue(vkh::DescriptorUpdateQueue &queue, uint32_t frameIndex) {
        // noop
    }


    void CPCCombine2Map::pipelineInitialized() {
        //noop
    }

    void CPCCombine2Map::renderContextRefreshed() {
        using namespace SharedImageContextIndices;
        auto &outDesc = getDescriptor(SET_OUTPUT_IMAGE);
        auto &outImg = outDesc.get<vkh::StorageImage>(0, BINDING_OUTPUT_MERGED_IMAGE);
        outImg.setImageContextMF(wc.getSharedImageContext().getImageContextMF(MF_MAIN_RENDER_IMAGE_PRIMARY));
        writeDescriptorMF([&outDesc](vkh::DescriptorUpdateQueue &queue, const uint32_t frameIndex) {
            outDesc.queue(queue, frameIndex, {}, {BINDING_OUTPUT_MERGED_IMAGE});
        });
    }


    void CPCCombine2Map::setAllLogIterations(const std::vector<double> &normal,
                                                  const std::vector<double> &zoomed) const {
        using namespace SharedDescriptorTemplate;
        auto &map2Desc = getDescriptor(SET_I2MAP);
        auto &map2DescNormalSSBO = map2Desc.get<vkh::ShaderStorage>(0, BINDING_I2MAP_SSBO_NORMAL);
        map2DescNormalSSBO.getHostObject().set<double>(TARGET_I2MAP_SSBO_NORMAL_LOG_ITERATION, normal);
        auto &map2DescZoomedSSBO = map2Desc.get<vkh::ShaderStorage>(0, BINDING_I2MAP_SSBO_ZOOMED);
        map2DescZoomedSSBO.getHostObject().set<double>(TARGET_I2MAP_SSBO_ZOOMED_LOG_ITERATION, zoomed);

        map2DescNormalSSBO.update();
        map2DescZoomedSSBO.update();
    }

    void CPCCombine2Map::setAllModularIterations(const std::vector<double> &normal,
                                                 const std::vector<double> &zoomed) const {
        vkh::BufferContext::fill(modularBuffers[0], normal);
        vkh::BufferContext::fill(modularBuffers[1], zoomed);
    }

    void CPCCombine2Map::destroyModularBuffers() {
        for (auto &context: modularBuffers) {
            if (context.buffer == VK_NULL_HANDLE)
                continue;
            vkh::BufferContext::unmapMemory(wc.core, context);
            vkh::BufferContext::destroyContext(wc.core, context);
            context = {};
        }
    }

    void CPCCombine2Map::set2MapSize(const VkExtent2D &extent, const bool useModular) {
        using namespace SharedDescriptorTemplate;
        const auto &[width, height] = extent;
        setExtent(extent);
        auto &iter = getDescriptor(SET_I2MAP);
        auto &iterNormalSSBO = iter.get<vkh::ShaderStorage>(0, BINDING_I2MAP_SSBO_NORMAL);
        iterNormalSSBO.getHostObject().resizeAndClear<double>(TARGET_I2MAP_SSBO_NORMAL_LOG_ITERATION, width * height);
        iterNormalSSBO.reloadBuffer();

        auto &iterZoomedSSBO = iter.get<vkh::ShaderStorage>(0, BINDING_I2MAP_SSBO_ZOOMED);
        iterZoomedSSBO.getHostObject().resizeAndClear<double>(TARGET_I2MAP_SSBO_ZOOMED_LOG_ITERATION, width * height);
        iterZoomedSSBO.reloadBuffer();

        destroyModularBuffers();
        for (uint32_t i = 0; i < modularBuffers.size(); ++i) {
            if (useModular) {
                modularBuffers[i] = vkh::BufferContext::createContext(
                        wc.core, {.size = static_cast<VkDeviceSize>(width) * height * MODULAR_CHANNELS * sizeof(double),
                                  .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                                  .properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                                VK_MEMORY_PROPERTY_HOST_COHERENT_BIT});
                vkh::BufferContext::mapMemory(wc.core, modularBuffers[i]);
            }
            iter.get<vkh::ExternShaderStorage>(0, BINDING_I2MAP_SSBO_NORMAL_MODULAR + i).context =
                    useModular ? modularBuffers[i] : engine.getSharedResource().dummyBuffer;
        }

        auto &iterOut = getDescriptor(SET_OUTPUT_ITERATION);
        auto &iterOutSSBO = iterOut.get<vkh::ShaderStorage>(0, DescIteration::BINDING_SSBO_ITERATION_MATRIX);
        iterOutSSBO.getHostObject().resizeAndClear<double>(DescIteration::TARGET_SSBO_LOG_ITERATION_BUFFER, width * height);
        iterOutSSBO.reloadBuffer();
        iterOutSSBO.localize(wc.getCommandPool());

        auto &iterOutUBO = iterOut.get<vkh::Uniform>(0, DescIteration::BINDING_UBO_ITERATION_INFO);
        iterOutUBO.getHostObject().set<glm::uvec2>(DescIteration::TARGET_UBO_ITERATION_EXTENT, {width, height});
        iterOutUBO.update(DescIteration::TARGET_UBO_ITERATION_EXTENT);


        writeDescriptorMF([&iter, &iterOut](vkh::DescriptorUpdateQueue &queue, const uint32_t frameIndex) {
            iter.queue(queue, frameIndex, {}, {BINDING_I2MAP_SSBO_NORMAL, BINDING_I2MAP_SSBO_ZOOMED, BINDING_I2MAP_SSBO_NORMAL_MODULAR,
                        BINDING_I2MAP_SSBO_ZOOMED_MODULAR});
            iterOut.queue(queue, frameIndex, {},
                          {DescIteration::BINDING_UBO_ITERATION_INFO, DescIteration::BINDING_SSBO_ITERATION_MATRIX});
        });
    }


    void CPCCombine2Map::configurePushConstant(vkh::PipelineLayoutManager &pipelineLayoutManager) {
        // noop
    }

    void CPCCombine2Map::configureDescriptors(std::vector<vkh::Descriptor *> &descriptors) {
        using namespace SharedDescriptorTemplate;
        auto normal = vkh::HostDataObjectManager();
        normal.reserveArray<double>(TARGET_I2MAP_SSBO_NORMAL_LOG_ITERATION, 1);
        auto normalSSBO = std::make_unique<vkh::ShaderStorage>(wc.core, std::move(normal),
                                                               vkh::BufferLocalization::ALWAYS_EXPOSED, false);
        auto zoomed = vkh::HostDataObjectManager();
        zoomed.reserveArray<double>(TARGET_I2MAP_SSBO_ZOOMED_LOG_ITERATION, 1);
        auto zoomedSSBO = std::make_unique<vkh::ShaderStorage>(wc.core, std::move(zoomed),
                                                               vkh::BufferLocalization::ALWAYS_EXPOSED, false);

        auto i2mapManager = vkh::DescriptorManager();
        i2mapManager.appendSSBO(BINDING_I2MAP_SSBO_NORMAL, VK_SHADER_STAGE_COMPUTE_BIT, std::move(normalSSBO));
        i2mapManager.appendSSBO(BINDING_I2MAP_SSBO_ZOOMED, VK_SHADER_STAGE_COMPUTE_BIT, std::move(zoomedSSBO));
        for (const uint32_t binding: {BINDING_I2MAP_SSBO_NORMAL_MODULAR, BINDING_I2MAP_SSBO_ZOOMED_MODULAR}) {
            i2mapManager.appendExternSSBO(
                    binding, VK_SHADER_STAGE_COMPUTE_BIT,
                    std::make_unique<vkh::ExternShaderStorage>(engine.getSharedResource().dummyBuffer));
        }
        appendUniqueDescriptor(SET_I2MAP, descriptors, std::move(i2mapManager));
        appendDescriptor<DescVideo>(SET_VIDEO, descriptors);
        appendDescriptor<DescPalette>(SET_PALETTE, descriptors);
        appendDescriptor<DescTime>(SET_TIME, descriptors);

        auto outputManager = vkh::DescriptorManager();
        outputManager.appendStorageImage(BINDING_OUTPUT_MERGED_IMAGE, VK_SHADER_STAGE_COMPUTE_BIT, std::make_unique<vkh::StorageImage>(wc.core, true));
        appendUniqueDescriptor(SET_OUTPUT_IMAGE, descriptors, std::move(outputManager));
        appendDescriptor<DescIteration>(SET_OUTPUT_ITERATION, descriptors);
        appendDescriptor<DescStripe>(SET_STRIPE, descriptors);
    }
} // namespace merutilm::rff2
