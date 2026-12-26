//
// Created by Merutilm on 2025-09-05.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once

#include "vulkan-helper/engine/executor/RenderPassFullscreenRecorder.hpp"
#include "vulkan-helper/engine/internal/RendererImGui.hpp"
#include "vulkan-helper/util/BarrierUtils.hpp"
#include "vulkan-helper/util/RenderContextUtils.hpp"

#include "../algorithm/PixelIterationBuffer.hpp"
#include "ZoomAnimationInfo.hpp"

#include "../data/GraphicsMatrixBuffer.h"
#include "../settings/Settings.h"
#include "../util/RendererUtils.hpp"
#include "../vulkan/CPCBoxBlur.hpp"
#include "../vulkan/CPCInterpolateIsolated.hpp"
#include "../vulkan/CPCIterate.hpp"
#include "../vulkan/CPCLightRays.hpp"
#include "../vulkan/RenderGraph0.hpp"
#include "../vulkan/RenderGraph1.hpp"
#include "../vulkan/RenderGraph3.hpp"
#include "../vulkan/RenderGraph4.hpp"
#include "../vulkan/RenderGraph5.hpp"
#include "../vulkan/RenderGraphDownsampleForBlur.hpp"
#include "../vulkan/RenderGraphPresentPrepareImgui.hpp"
#include "../vulkan/desc/SharedDescriptorStorage.hpp"


namespace merutilm::rff2 {
    struct RFF2Renderer final : vkh::RendererImGui {


        const Settings &settings;
        const ZoomAnimationInfo &zoomAnimationInfo;

#ifdef USE_EXPERIMENTAL_3D
        vkh::RenderContext *rc1 = nullptr;
        RenderGraph1 *rg1 = nullptr;
#endif

        vkh::RenderContext *rc0 = nullptr;
        vkh::RenderContext *rcDownsample = nullptr;
        vkh::RenderContext *rc3 = nullptr;
        vkh::RenderContext *rc4 = nullptr;
        vkh::RenderContext *rc5 = nullptr;
        vkh::RenderContext *rcPresent = nullptr;

        RenderGraph0 *rg0 = nullptr;
        RenderGraphDownsampleForBlur *rccDownsample = nullptr;
        RenderGraph3 *rg3 = nullptr;
        RenderGraph4 *rg4 = nullptr;
        RenderGraph5 *rg5 = nullptr;
        RenderGraphPresentPrepareImgui *rccPresentPrepare = nullptr;

        CPCIterate<float> *computeIterateFloat = nullptr;
        CPCIterate<fex> *computeIterateFex = nullptr;
        CPCIterate<float, ComputeShaderHNREMode::SPECIAL> *computeHNREIterateFloat = nullptr;
        CPCIterate<fex, ComputeShaderHNREMode::SPECIAL> *computeHNREIterateFex = nullptr;
        CPCIterate<float, ComputeShaderHNREMode::GENERAL> *computeHNREGeneralIterateFloat = nullptr;
        CPCIterate<fex, ComputeShaderHNREMode::GENERAL> *computeHNREGeneralIterateFex = nullptr;
        CPCInterpolateIsolated *computeIgnoreIsolated = nullptr;
        CPCBoxBlur *computeBoxBlur = nullptr;
        CPCLightRays *computeLightRays = nullptr;


        std::unique_ptr<SharedDescriptorStorage> descriptorStorage = nullptr;
        std::unique_ptr<PixelIterationBuffer> pixelIterationBuffer = nullptr;

        bool updateStagingBuffer = false;
        // true if the image of the last frame must be captured, to show it until the pixels are computed
        bool captureSnapshot = false;
        // empty if the images are recreated and nothing is rendered yet
        std::optional<uint32_t> lastFrameIndex;

        // what the automatic interval of the displayed pixels depends on
        IterationRange displayedRange;
        PaletteDistribution displayedDistribution;
        AutoIntervalRanges displayedIntervalRanges;

        template<typename F>
            requires std::is_invocable_v<F>
        explicit RFF2Renderer(vkh::Engine &engine, vkh::WindowContext &wc, Settings &settings,
                              ZoomAnimationInfo &zoomAnimationInfo, F &&renderFunc) :
            RendererImGui(engine, wc, std::forward<F>(renderFunc)), settings(settings),
            zoomAnimationInfo(zoomAnimationInfo) {
            RFF2Renderer::init();
        }

        ~RFF2Renderer() override { RFF2Renderer::cleanup(); }

        RFF2Renderer(const RFF2Renderer &) = delete;

        RFF2Renderer &operator=(const RFF2Renderer &) = delete;

        RFF2Renderer(RFF2Renderer &&) = delete;

        RFF2Renderer &operator=(RFF2Renderer &&) = delete;


        /**
         * Uploads the modular lengths, and reallocates the modular buffer if the number of the channels is changed.
         * The staging buffers must be filled with the same key.
         */
        void displayModular(const bool filled = true) {
            const ModularIterationKey key = filled ? pixelIterationBuffer->getModularKey() : ModularIterationKey{};
            // all channels are empty after the buffer is reallocated
            updateStagingBuffer |= descriptorStorage->iteration->resetModularBuffer(
                    pixelIterationBuffer->getWidth(), pixelIterationBuffer->getHeight(),
                    pixelIterationBuffer->getModularChannels());
            descriptorStorage->iteration->setModularLengths(key.lengths);
            descriptorStorage->iteration->setIterationUnit(
                    rff_math::log10(pixelIterationBuffer->getPeriodMat().getUnit()),
                    pixelIterationBuffer->getPaletteLayerIteration().getSkippedLoops());

            // keep the previous range if no pixels are computed yet
            if (const IterationRange range = pixelIterationBuffer->getIterationRange(); !range.isEmpty()) {
                displayedRange = range;
                displayedDistribution = pixelIterationBuffer->getDistribution();
            }
            displayedIntervalRanges = AutoIntervalRanges::from(
                    key, displayedRange, displayedDistribution.range, [this](const size_t channel, const size_t index) {
                        return pixelIterationBuffer->modularBuf(channel)[index];
                    });
            displayAutoInterval();
        }

        /** Applies the range of the displayed pixels to the palette, the stripe and the slope. */
        void displayAutoInterval() {
            // the displayed modular values are not generated by the current settings if the previous image is remained
            const bool modularAvailable =
                    pixelIterationBuffer->getModularKey() == ModularIterationKey::from(settings.shader);
            const AutoIntervalSources sources = AutoIntervalSources::from(settings.shader);
            descriptorStorage->iteration->setAutoIntervals(
                    displayedIntervalRanges.createIntervals(sources, modularAvailable), sources,
                    wc.getWindow()->getTime());
            descriptorStorage->iteration->setPaletteDistribution(displayedDistribution.ranks,
                                                                 displayedDistribution.modular, settings.shader.palette);
            descriptorStorage->iteration->setPaletteStrengths(displayedDistribution.createStrengths(
                    settings.shader.palette, getPaletteIntervalLength()));
        }

        /** The interval of the lowest level of the palette. */
        [[nodiscard]] double getPaletteIntervalLength() const {
            const AutoInterval &interval =
                    descriptorStorage->iteration->getAutoIntervals()[static_cast<size_t>(ModularChannel::PALETTE)];
            return interval.isActive() ? interval.length : settings.shader.palette.iterationInterval;
        }

    protected:
        void init() override {

            const auto swapchainImageContextGetter = [this] {
                const auto &swapchain = wc.getSwapchain();
                return vkh::ImageContext::fromSwapchain(wc.core, swapchain);
            };
            descriptorStorage = std::make_unique<SharedDescriptorStorage>(engine, wc);
            pixelIterationBuffer = std::make_unique<PixelIterationBuffer>(engine.getCore());

            computeIterateFloat = vkh::ComputePipelineConfigurator::createComputePipeline<CPCIterate<float>>(
                    configurators, engine, wc);
            computeIterateFex =
                    vkh::ComputePipelineConfigurator::createComputePipeline<CPCIterate<fex>>(configurators, engine, wc);
            computeHNREIterateFloat = vkh::ComputePipelineConfigurator::createComputePipeline<
                    CPCIterate<float, ComputeShaderHNREMode::SPECIAL>>(configurators, engine, wc);
            computeHNREIterateFex = vkh::ComputePipelineConfigurator::createComputePipeline<
                    CPCIterate<fex, ComputeShaderHNREMode::SPECIAL>>(configurators, engine, wc);
            computeHNREGeneralIterateFloat = vkh::ComputePipelineConfigurator::createComputePipeline<
                    CPCIterate<float, ComputeShaderHNREMode::GENERAL>>(configurators, engine, wc);
            computeHNREGeneralIterateFex = vkh::ComputePipelineConfigurator::createComputePipeline<
                    CPCIterate<fex, ComputeShaderHNREMode::GENERAL>>(configurators, engine, wc);
            computeIgnoreIsolated = vkh::ComputePipelineConfigurator::createComputePipeline<CPCInterpolateIsolated>(
                    configurators, engine, wc);
            computeBoxBlur =
                    vkh::ComputePipelineConfigurator::createComputePipeline<CPCBoxBlur>(configurators, engine, wc);
            computeLightRays =
                    vkh::ComputePipelineConfigurator::createComputePipeline<CPCLightRays>(configurators, engine, wc);
            rc0 = vkh::RenderContextUtils::attachRenderContext<RenderGraph0>(
                    &rg0, configurators, engine, wc,
                    [this] {
                        return RendererUtils::getInternalImageExtent(wc.getSwapchain().getSwapchainExtent(),
                                                                     settings.render.display.clarityMultiplier);
                    },
                    swapchainImageContextGetter);
#ifdef USE_EXPERIMENTAL_3D
            rc1 = vkh::RenderContextUtils::attachRenderContext<RenderGraph1>(
                    &rg1, configurators, engine, wc,
                    [this] {
                        return RendererUtils::getInternalImageExtent(wc.getSwapchain().getSwapchainExtent(),
                                                                     settings.render.display.clarityMultiplier);
                    },
                    swapchainImageContextGetter);
#endif
            rcDownsample = vkh::RenderContextUtils::attachRenderContext<RenderGraphDownsampleForBlur>(
                    &rccDownsample, configurators, engine, wc,
                    [this] {
                        return RendererUtils::getBlurredImageExtent(wc.getSwapchain().getSwapchainExtent(),
                                                                    settings.render.display.clarityMultiplier);
                    },
                    swapchainImageContextGetter);
            rc3 = vkh::RenderContextUtils::attachRenderContext<RenderGraph3>(
                    &rg3, configurators, engine, wc,
                    [this] {
                        return RendererUtils::getInternalImageExtent(wc.getSwapchain().getSwapchainExtent(),
                                                                     settings.render.display.clarityMultiplier);
                    },
                    swapchainImageContextGetter);
            rc4 = vkh::RenderContextUtils::attachRenderContext<RenderGraph4>(
                    &rg4, configurators, engine, wc,
                    [this] {
                        return RendererUtils::getInternalImageExtent(wc.getSwapchain().getSwapchainExtent(),
                                                                     settings.render.display.clarityMultiplier);
                    },
                    swapchainImageContextGetter);
            rc5 = vkh::RenderContextUtils::attachRenderContext<RenderGraph5>(
                    &rg5, configurators, engine, wc,
                    [this] {
                        return RendererUtils::getInternalImageExtent(wc.getSwapchain().getSwapchainExtent(),
                                                                     settings.render.display.clarityMultiplier);
                    },
                    swapchainImageContextGetter);
            rcPresent = vkh::RenderContextUtils::attachRenderContext<RenderGraphPresentPrepareImgui>(
                    &rccPresentPrepare, configurators, engine, wc,
                    [this] { return wc.getSwapchain().getSwapchainExtent(); }, swapchainImageContextGetter);

            finishPipelineInitialization();
        }


        void beforeCmdRender() override {
            RendererImGui::beforeCmdRender();
            const auto mouseAdditionalZoom = static_cast<float>(std::pow(10.0, -zoomAnimationInfo.targetLogZoomOffset));
            const auto mouseOffset = (zoomAnimationInfo.targetMouseZoomOffset - glm::vec2{0.5, 0.5}) +
                                     zoomAnimationInfo.targetMouseDragOffset;

            descriptorStorage->time->setToCurrentTime(frameIndex);
            descriptorStorage->surface->set(settings.shader.surface, mouseAdditionalZoom, mouseOffset, frameIndex);
            descriptorStorage->edgeGlow->set(settings.shader.edgeGlow, mouseAdditionalZoom, frameIndex);

            computeBoxBlur->setBlurInfo(CPCBoxBlur::DESC_INDEX_BLUR_TARGET_FOG,
                                        std::min(1.0f, settings.shader.fog.radius * mouseAdditionalZoom), frameIndex);
            computeBoxBlur->setBlurInfo(CPCBoxBlur::DESC_INDEX_BLUR_TARGET_BLOOM,
                                        std::min(1.0f, settings.shader.bloom.radius * mouseAdditionalZoom), frameIndex);
        }


        void cmdRender(const uint32_t swapchainImageIndex) override {

            const auto &commandBuffer = wc.getCommandBufferGroup().getCommandBuffer(frameIndex);
            const auto mfg = [this](const uint32_t index) {
                return wc.getSharedImageContext().getImageContextMF(index)[frameIndex].image;
            };

            cmdCaptureSnapshot(commandBuffer.getCommandBufferHandle());

            if (updateStagingBuffer) {
                updateStagingBuffer = false;

                descriptorStorage->iteration->cmdRefreshIterations(
                        commandBuffer, pixelIterationBuffer->logBuf().getContext());
                auto &ctx = descriptorStorage->iteration->getResultIterationBuffer();
                vkh::BarrierUtils::cmdBufferMemoryBarrier(commandBuffer.getCommandBufferHandle(),
                                                          VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                                                          ctx.buffer, 0, ctx.bufferSize, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                                          VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);

                for (size_t i = 0; i < VIDEO_MODULAR_CHANNELS; ++i) {
                    if (pixelIterationBuffer->getModularKey().isActive(i)) {
                        descriptorStorage->iteration->cmdRefreshModular(
                                commandBuffer, pixelIterationBuffer->modularBuf(i).getContext(), i);
                    }
                }
                if (pixelIterationBuffer->isUsingModular()) {
                    auto &modCtx = descriptorStorage->iteration->getModularIterationBuffer();
                    vkh::BarrierUtils::cmdBufferMemoryBarrier(commandBuffer.getCommandBufferHandle(),
                                                              VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                                                              modCtx.buffer, 0, modCtx.bufferSize,
                                                              VK_PIPELINE_STAGE_TRANSFER_BIT,
                                                              VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
                }
            }


            // [BARRIER] Safe-copy iteration buffer

#ifdef USE_EXPERIMENTAL_3D
            if (settings.shader.fractal3D.use) {
                vkh::RenderPassFullscreenRecorder::cmdFullscreenInternalRenderPass(wc, *rc1, frameIndex);
            } else {
                vkh::RenderPassFullscreenRecorder::cmdFullscreenInternalRenderPass(wc, *rc0, frameIndex);
            }
#else
            vkh::RenderPassFullscreenRecorder::cmdFullscreenInternalRenderPass(wc, *rc0, frameIndex);
#endif

            // [IN] EXTERNAL
            // [SUBPASS OUT] PRIMARY (color)

            vkh::BarrierUtils::cmdSynchronizeImageWriteToRead(
                    commandBuffer.getCommandBufferHandle(),
                    mfg(SharedImageContextIndices::MF_MAIN_RENDER_IMAGE_PRIMARY),
                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1,
                    VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
            // [BARRIER] PRIMARY

            rccDownsample->descIndexer = RenderGraphDownsampleForBlur::DescIndexer::FOG;
            vkh::RenderPassFullscreenRecorder::cmdFullscreenInternalRenderPass(wc, *rcDownsample, frameIndex);

            // [IN] PRIMARY
            // [OUT] DOWNSAMPLED_PRIMARY

            vkh::BarrierUtils::cmdSynchronizeImageWriteToRead(
                    commandBuffer.getCommandBufferHandle(),
                    mfg(SharedImageContextIndices::MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_PRIMARY), VK_IMAGE_LAYOUT_GENERAL,
                    VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                    VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);

            // [BARRIER] DOWNSAMPLED_PRIMARY

            computeBoxBlur->cmdGaussianBlur(frameIndex, CPCBoxBlur::DESC_INDEX_BLUR_TARGET_FOG);

            // [IN] DOWNSAMPLED_PRIMARY
            // [OUT] DOWNSAMPLED_SECONDARY

            vkh::BarrierUtils::cmdSynchronizeImageWriteToRead(
                    commandBuffer.getCommandBufferHandle(),
                    mfg(SharedImageContextIndices::MF_MAIN_RENDER_IMAGE_PRIMARY),
                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1,
                    VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
            vkh::BarrierUtils::cmdImageMemoryBarrier(
                    commandBuffer.getCommandBufferHandle(),
                    mfg(SharedImageContextIndices::MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_SECONDARY),
                    VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_GENERAL,
                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1,
                    VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
            // [BARRIER] PRIMARY
            // [BARRIER] DOWNSAMPLED_SECONDARY

            vkh::RenderPassFullscreenRecorder::cmdFullscreenInternalRenderPass(wc, *rc3, frameIndex);

            // [IN] PRIMARY
            // [IN] DOWNSAMPLED_SECONDARY
            // [PRESERVED SUBPASS OUT] SECONDARY
            // [SUBPASS IN] SECONDARY
            // [OUT] PRIMARY (Threshold Masked)

            vkh::BarrierUtils::cmdSynchronizeImageWriteToRead(
                    commandBuffer.getCommandBufferHandle(),
                    mfg(SharedImageContextIndices::MF_MAIN_RENDER_IMAGE_PRIMARY),
                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1,
                    VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);

            // [BARRIER] PRIMARY

            rccDownsample->descIndexer = RenderGraphDownsampleForBlur::DescIndexer::BLOOM;
            vkh::RenderPassFullscreenRecorder::cmdFullscreenInternalRenderPass(wc, *rcDownsample, frameIndex);
            // [IN] PRIMARY
            // [OUT] DOWNSAMPLED_PRIMARY

            vkh::BarrierUtils::cmdSynchronizeImageWriteToRead(
                    commandBuffer.getCommandBufferHandle(),
                    mfg(SharedImageContextIndices::MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_PRIMARY), VK_IMAGE_LAYOUT_GENERAL,
                    VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                    VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
            // [BARRIER] DOWNSAMPLED_PRIMARY

            computeLightRays->cmdLightRays(frameIndex);
            computeBoxBlur->cmdGaussianBlur(frameIndex, CPCBoxBlur::DESC_INDEX_BLUR_TARGET_BLOOM);

            // [IN] DOWNSAMPLED_PRIMARY
            // [OUT] DOWNSAMPLED_SECONDARY
            // [OUT] DOWNSAMPLED_LIGHT_RAYS

            vkh::BarrierUtils::cmdSynchronizeImageWriteToRead(
                    commandBuffer.getCommandBufferHandle(),
                    mfg(SharedImageContextIndices::MF_MAIN_RENDER_IMAGE_SECONDARY),
                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1,
                    VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
            vkh::BarrierUtils::cmdImageMemoryBarrier(
                    commandBuffer.getCommandBufferHandle(),
                    mfg(SharedImageContextIndices::MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_SECONDARY),
                    VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_GENERAL,
                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1,
                    VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
            vkh::BarrierUtils::cmdImageMemoryBarrier(
                    commandBuffer.getCommandBufferHandle(),
                    mfg(SharedImageContextIndices::MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_LIGHT_RAYS),
                    VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_GENERAL,
                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1,
                    VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);

            // [BARRIER] SECONDARY
            // [BARRIER] DOWNSAMPLED_SECONDARY
            // [BARRIER] DOWNSAMPLED_LIGHT_RAYS


            vkh::RenderPassFullscreenRecorder::cmdFullscreenInternalRenderPass(wc, *rc4, frameIndex);

            // [IN] SECONDARY
            // [IN] DOWNSAMPLED_SECONDARY
            // [IN] DOWNSAMPLED_LIGHT_RAYS
            // [OUT] SECONDARY

            vkh::BarrierUtils::cmdSynchronizeImageWriteToRead(
                    commandBuffer.getCommandBufferHandle(),
                    mfg(SharedImageContextIndices::MF_MAIN_RENDER_IMAGE_SECONDARY),
                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1,
                    VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);

            // [BARRIER] SECONDARY


            vkh::RenderPassFullscreenRecorder::cmdFullscreenInternalRenderPass(wc, *rc5, frameIndex);
            // [IN] SECONDARY
            // [OUT] PRIMARY

            vkh::BarrierUtils::cmdSynchronizeImageWriteToRead(
                    commandBuffer.getCommandBufferHandle(),
                    mfg(SharedImageContextIndices::MF_MAIN_RENDER_IMAGE_PRIMARY),
                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1,
                    VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);

            // [BARRIER] PRIMARY

            vkh::RenderPassFullscreenRecorder::cmdFullscreenForSwapchainRenderPass(wc, *rcPresent, frameIndex,
                                                                                   swapchainImageIndex);
            // [IN] PRIMARY
            // [OUT] EXTERNAL

            vkh::BarrierUtils::cmdOverlaySwapchain(
                    wc.getCommandBufferGroup().getCommandBuffer(frameIndex).getCommandBufferHandle(),
                    wc.getSwapchain().getSwapchainImages()[swapchainImageIndex]);

            RendererImGui::cmdRender(swapchainImageIndex);
            lastFrameIndex = frameIndex;
        }

        void cleanup() override { pixelIterationBuffer = nullptr; }

    private:
        /** The result of the last frame is already zoomed and moved, so it is only required to copy. */
        void cmdCaptureSnapshot(const VkCommandBuffer cbh) {
            if (lastFrameIndex && !captureSnapshot)
                return;

            captureSnapshot = false;
            using namespace SharedImageContextIndices;
            auto &sic = wc.getSharedImageContext();
            const vkh::ImageContext &snapshot = sic.getImageContext(MAIN_RENDER_IMAGE_SNAPSHOT);

            // the frames in flight can be reading the snapshot
            vkh::BarrierUtils::cmdImageMemoryBarrier(
                    cbh, snapshot.image, VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
                    VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1,
                    VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);

            if (lastFrameIndex) {
                const vkh::ImageContext &result =
                        sic.getImageContextMF(MF_MAIN_RENDER_IMAGE_PRIMARY)[*lastFrameIndex];
                vkh::BarrierUtils::cmdImageMemoryBarrier(
                        cbh, result.image, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                        VK_IMAGE_ASPECT_COLOR_BIT, 0, 1,
                        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                        VK_PIPELINE_STAGE_TRANSFER_BIT);
                vkh::BufferImageContextUtils::cmdCopyEqualSizeImage(cbh, 0, result, snapshot);
                vkh::BarrierUtils::cmdImageMemoryBarrier(
                        cbh, result.image, VK_ACCESS_TRANSFER_READ_BIT, VK_ACCESS_SHADER_READ_BIT,
                        VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                        VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_PIPELINE_STAGE_TRANSFER_BIT,
                        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
            } else {
                constexpr VkClearColorValue BLACK = {.float32 = {0, 0, 0, 1}};
                vkh::BufferImageContextUtils::cmdClearImage(cbh, snapshot, BLACK);
            }

            vkh::BarrierUtils::cmdImageMemoryBarrier(
                    cbh, snapshot.image, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                    VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                    VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_PIPELINE_STAGE_TRANSFER_BIT,
                    VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
        }

    };
} // namespace merutilm::rff2
