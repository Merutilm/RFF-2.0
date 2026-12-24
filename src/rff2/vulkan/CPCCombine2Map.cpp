//
// Created by Merutilm on 2025-09-06.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#include "CPCCombine2Map.hpp"

#include "../settings/ShdPaletteSettings.h"
#include "SharedImageContextIndices.hpp"
#include "desc/SharedDescriptorTemplate.hpp"
#include "vulkan-helper/engine/executor/ScopedNewCommandBufferExecutor.hpp"
#include "vulkan-helper/util/BarrierUtils.hpp"
#include "vulkan-helper/util/BufferImageContextUtils.hpp"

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


    void CPCCombine2Map::setLogIterations(const bool zoomed, const std::span<const double> values) const {
        upload(values, mapBuffers[zoomed ? BINDING_I2MAP_SSBO_ZOOMED : BINDING_I2MAP_SSBO_NORMAL], 0);
    }

    void CPCCombine2Map::setModularIterations(const bool zoomed, const size_t channel,
                                              const std::span<const double> values) const {
        const size_t len = stagingBuffer.bufferSize / sizeof(double);
        upload(values, mapBuffers[zoomed ? BINDING_I2MAP_SSBO_ZOOMED_MODULAR : BINDING_I2MAP_SSBO_NORMAL_MODULAR],
               channel * len);
    }

    void CPCCombine2Map::moveZoomedToNormal() {
        std::swap(mapBuffers[BINDING_I2MAP_SSBO_NORMAL], mapBuffers[BINDING_I2MAP_SSBO_ZOOMED]);
        std::swap(mapBuffers[BINDING_I2MAP_SSBO_NORMAL_MODULAR], mapBuffers[BINDING_I2MAP_SSBO_ZOOMED_MODULAR]);
        updateMapDescriptors();
    }

    void CPCCombine2Map::updateMapDescriptors() {
        auto &iter = getDescriptor(SET_I2MAP);
        for (uint32_t i = 0; i < mapBuffers.size(); ++i) {
            iter.get<vkh::ExternShaderStorage>(0, i).context =
                    mapBuffers[i].buffer != VK_NULL_HANDLE ? mapBuffers[i] : engine.getSharedResource().dummyBuffer;
        }
        writeDescriptorMF([&iter](vkh::DescriptorUpdateQueue &queue, const uint32_t frameIndex) {
            iter.queue(queue, frameIndex, {}, {BINDING_I2MAP_SSBO_NORMAL, BINDING_I2MAP_SSBO_ZOOMED, BINDING_I2MAP_SSBO_NORMAL_MODULAR,
                        BINDING_I2MAP_SSBO_ZOOMED_MODULAR});
        });
    }

    void CPCCombine2Map::upload(const std::span<const double> values, const vkh::BufferContext &dst,
                                const size_t dstIndex) const {
        if (!values.empty() && values.size_bytes() != stagingBuffer.bufferSize)
            throw vkh::exception_invalid_args("The size of the map is different from the video");
        auto *staging = reinterpret_cast<double *>(stagingBuffer.mappedMemory);
        if (values.empty())
            std::fill_n(staging, stagingBuffer.bufferSize / sizeof(double), 0.0);
        else
            std::ranges::copy(values, staging);
        const vkh::ScopedNewCommandBufferExecutor executor(wc.core, wc.getCommandPool());
        vkh::BufferImageContextUtils::cmdCopyBuffer(executor.getCommandBuffer(), stagingBuffer, dst,
                                                    dstIndex * sizeof(double));
        vkh::BarrierUtils::cmdBufferMemoryBarrier(executor.getCommandBuffer().getCommandBufferHandle(),
                                                  VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, dst.buffer, 0,
                                                  dst.bufferSize, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                                  VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
    }

    void CPCCombine2Map::destroyMapBuffers() {
        for (auto &context: mapBuffers) {
            if (context.buffer != VK_NULL_HANDLE)
                vkh::BufferContext::destroyContext(wc.core, context);
            context = {};
        }
        if (stagingBuffer.buffer != VK_NULL_HANDLE) {
            vkh::BufferContext::unmapMemory(wc.core, stagingBuffer);
            vkh::BufferContext::destroyContext(wc.core, stagingBuffer);
            stagingBuffer = {};
        }
    }

    void CPCCombine2Map::set2MapSize(const VkExtent2D &extent, const size_t modularChannels) {
        using namespace SharedDescriptorTemplate;
        const auto &[width, height] = extent;
        setExtent(extent);
        const VkDeviceSize size = static_cast<VkDeviceSize>(width) * height * sizeof(double);
        destroyMapBuffers();
        for (uint32_t i = 0; i < mapBuffers.size(); ++i) {
            const bool isModular = i >= BINDING_I2MAP_SSBO_NORMAL_MODULAR;
            if (!isModular || modularChannels > 0) {
                mapBuffers[i] = vkh::BufferContext::createContext(
                        wc.core, {.size = isModular ? size * modularChannels : size,
                                  .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                  .properties = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT});
            }
        }
        updateMapDescriptors();
        stagingBuffer = vkh::BufferContext::createContext(
                wc.core, {.size = size,
                          .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                          .properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT});
        vkh::BufferContext::mapMemory(wc.core, stagingBuffer);

        auto &iterOut = getDescriptor(SET_OUTPUT_ITERATION);
        auto &iterOutSSBO = iterOut.get<vkh::ShaderStorage>(0, DescIteration::BINDING_SSBO_ITERATION_MATRIX);
        iterOutSSBO.getHostObject().resizeAndClear<double>(DescIteration::TARGET_SSBO_LOG_ITERATION_BUFFER, width * height);
        iterOutSSBO.reloadBuffer();
        vkh::BufferImageContextUtils::localize(wc.getCommandPool(), iterOutSSBO.getBufferContext());

        auto &iterOutUBO = iterOut.get<vkh::Uniform>(0, DescIteration::BINDING_UBO_ITERATION_INFO);
        iterOutUBO.getHostObject().set<glm::uvec2>(DescIteration::TARGET_UBO_ITERATION_EXTENT, {width, height});
        iterOutUBO.update(DescIteration::TARGET_UBO_ITERATION_EXTENT);


        writeDescriptorMF([&iterOut](vkh::DescriptorUpdateQueue &queue, const uint32_t frameIndex) {
            iterOut.queue(queue, frameIndex, {},
                          {DescIteration::BINDING_UBO_ITERATION_INFO, DescIteration::BINDING_SSBO_ITERATION_MATRIX});
        });
    }


    void CPCCombine2Map::configurePushConstant(vkh::PipelineLayoutManager &pipelineLayoutManager) {
        // noop
    }

    void CPCCombine2Map::configureDescriptors(std::vector<vkh::Descriptor *> &descriptors) {
        using namespace SharedDescriptorTemplate;
        auto i2mapManager = vkh::DescriptorManager();
        for (uint32_t binding = 0; binding < mapBuffers.size(); ++binding) {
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
