//
// Created by Merutilm on 8/27/26.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <concepts>
#include <memory>

#include "vulkan-helper/engine/cmd/CommandBuffer.hpp"
#include "vulkan-helper/engine/executor/ScopedNewCommandBufferExecutor.hpp"
#include "vulkan-helper/engine/sync/Fence.hpp"
#include "vulkan-helper/handle/WindowContextHandler.hpp"
#include "vulkan-helper/util/BarrierUtils.hpp"
#include "vulkan-helper/util/BufferImageContextUtils.hpp"
namespace merutilm::rff2 {

    struct ComputeShaderRenderManager final : vkh::WindowContextHandler{

        std::unique_ptr<vkh::CommandPool> commandPool;
        std::unique_ptr<vkh::CommandBuffer> commandBuffer;
        std::unique_ptr<vkh::Fence> fence;

        vkh::BufferContext dstBatchBuffer = {};
        vkh::BufferContext dstIterBuffer = {};
        VkExtent2D bufferExtent = {0, 0};

        /** The iterations of each level, empty if it is not required. */
        vkh::BufferContext rawIterationBuffer = {};

        explicit ComputeShaderRenderManager(vkh::WindowContext & wc) : WindowContextHandler(wc){
            ComputeShaderRenderManager::init();
        }

        ~ComputeShaderRenderManager() override {
            ComputeShaderRenderManager::cleanup();
        }

        ComputeShaderRenderManager(ComputeShaderRenderManager &) = delete;

        ComputeShaderRenderManager &operator=(ComputeShaderRenderManager &) = delete;

        ComputeShaderRenderManager(ComputeShaderRenderManager &&) = delete;

        ComputeShaderRenderManager & operator=(ComputeShaderRenderManager &&) = delete;


        void tryCreateOrResizeTransferDstBuffer(const vkh::BufferContext &batchCtx, const vkh::BufferContext &iterCtx, const VkExtent2D &extent) {

            if (extent.width != bufferExtent.width || extent.height != bufferExtent.height) {
                if (bufferExtent.width > 0 && bufferExtent.height > 0) {
                    vkh::BufferContext::destroyContext(wc.core, dstBatchBuffer);
                    vkh::BufferContext::destroyContext(wc.core, dstIterBuffer);
                }

                bufferExtent = extent;

                dstBatchBuffer = vkh::BufferContext::createContext(
                   wc.core, {.size = batchCtx.bufferSize,
                                       .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                       .properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT});
                dstIterBuffer = vkh::BufferContext::createContext(
                   wc.core, {.size = iterCtx.bufferSize,
                                       .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                       .properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT});

                vkh::BufferContext::mapMemory(wc.core, dstBatchBuffer);
                vkh::BufferContext::mapMemory(wc.core, dstIterBuffer);

            }
        }

        /**
         * Allocates the buffer and fills it with zero.
         * @param size 0 to release the memory
         */
        void resetRawIterationBuffer(const VkDeviceSize size) {
            if (rawIterationBuffer.bufferSize != size) {
                vkh::BufferContext::destroyContext(wc.core, rawIterationBuffer);
                rawIterationBuffer = {};
            }
            if (size == 0)
                return;

            if (rawIterationBuffer.bufferSize == 0) {
                rawIterationBuffer = vkh::BufferContext::createContext(
                        wc.core, {.size = size,
                                  .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
                                           VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                  .properties = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT});
            }
            // NEW COMMAND BUFFER
            {
                const auto cex = vkh::ScopedNewCommandBufferExecutor(wc.core, *commandPool);
                vkh::BufferImageContextUtils::cmdClearBuffer(cex.getCommandBuffer().getCommandBufferHandle(),
                                                             rawIterationBuffer);
            }
            wc.core.getLogicalDevice().waitDeviceIdle();
        }

        /** Copies the buffer to the temporary memory which is fast to read, and passes it to the reader. */
        template<std::invocable<const std::byte *> F>
        void readRawIterationBuffer(F &&reader) {
            vkh::BufferContext dstBuffer = vkh::BufferContext::createContext(
                    wc.core, {.size = rawIterationBuffer.bufferSize,
                              .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                              .properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT |
                                            VK_MEMORY_PROPERTY_HOST_CACHED_BIT});
            vkh::BufferContext::mapMemory(wc.core, dstBuffer);
            // NEW COMMAND BUFFER
            {
                const auto cex = vkh::ScopedNewCommandBufferExecutor(wc.core, *commandPool);
                vkh::BarrierUtils::cmdBufferMemoryBarrier(
                        cex.getCommandBuffer().getCommandBufferHandle(), VK_ACCESS_SHADER_WRITE_BIT,
                        VK_ACCESS_TRANSFER_READ_BIT, rawIterationBuffer.buffer, 0, rawIterationBuffer.bufferSize,
                        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
                vkh::BufferImageContextUtils::cmdCopyBuffer(cex.getCommandBuffer(), rawIterationBuffer, dstBuffer);
            }
            wc.core.getLogicalDevice().waitDeviceIdle();

            std::forward<F>(reader)(dstBuffer.mappedMemory);
            vkh::BufferContext::unmapMemory(wc.core, dstBuffer);
            vkh::BufferContext::destroyContext(wc.core, dstBuffer);
        }

    protected:
        void init() override {
            commandPool = std::make_unique<vkh::CommandPool>(wc.core);
            commandBuffer = std::make_unique<vkh::CommandBuffer>(wc.core, *commandPool);
            fence = std::make_unique<vkh::Fence>(wc.core);
        }

        void cleanup() override {
            if (bufferExtent.width > 0 && bufferExtent.height > 0) {
                vkh::BufferContext::destroyContext(wc.core, dstBatchBuffer);
                vkh::BufferContext::destroyContext(wc.core, dstIterBuffer);
            }
            resetRawIterationBuffer(0);
            commandBuffer = nullptr;
            commandPool = nullptr;
            fence = nullptr;
        }
    };
}