//
// Created by Merutilm on 2025-09-06.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <vulkan-helper/util/RenderContextUtils.hpp>
#include "../util/RendererUtils.hpp"
#include "../vulkan/CPCBoxBlur.hpp"
#include "../vulkan/CPCLightRays.hpp"
#include "../vulkan/CPCCombine2Map.hpp"
#include "../vulkan/CPCImageRGBA2BGRA.hpp"
#include "../vulkan/RenderGraph2.hpp"
#include "../vulkan/RenderGraph3.hpp"
#include "../vulkan/RenderGraph4.hpp"
#include "../vulkan/RenderGraphDownsampleForBlur.hpp"
#include "../vulkan/RenderGraphPresent.hpp"
#include "../vulkan/RenderGraphStatic2Image.hpp"
#include "../vulkan/desc/SharedDescriptorStorage.hpp"
#include "vulkan-helper/engine/executor/RenderPassFullscreenRecorder.hpp"
#include "vulkan-helper/engine/graphics/Renderer.hpp"
#include "vulkan-helper/util/BarrierUtils.hpp"

namespace merutilm::rff2 {
    struct VideoWindowRenderer final : public vkh::Renderer {

        const Settings &settings;
        vkh::RenderContext *rcStatic2 = nullptr;
        vkh::RenderContext *rcDownsample = nullptr;
        vkh::RenderContext *rc2 = nullptr;
        vkh::RenderContext *rc3 = nullptr;
        vkh::RenderContext *rc4 = nullptr;
        vkh::RenderContext *rcPresent = nullptr;

        RenderGraphStatic2Image *rgStatic2 = nullptr;
        RenderGraphDownsampleForBlur *rgDownsample = nullptr;
        RenderGraph2 *rg2 = nullptr;
        RenderGraph3 *rg3 = nullptr;
        RenderGraph4 *rg4 = nullptr;
        RenderGraphPresent *rgPresent = nullptr;

        CPCCombine2Map *computeCombine2Map = nullptr;
        CPCBoxBlur *computeBoxBlur = nullptr;
        CPCLightRays *computeLightRays = nullptr;
        CPCImageRGBA2BGRA *computeImageRGBA2BGRA = nullptr;

        std::unique_ptr<SharedDescriptorStorage> descriptorStorage;

        const VkExtent2D &videoExtent;

        bool isStaticImages = false;
        double currentSec = 0.0f;
        double currentFrame = 0.0f;

        explicit VideoWindowRenderer(vkh::Engine &engine, vkh::WindowContext &wc, const Settings &settings,
                                     const VkExtent2D &videoExtent) :
            Renderer(engine, wc), settings(settings), videoExtent(videoExtent) {
            VideoWindowRenderer::init();
        }

        ~VideoWindowRenderer() override { VideoWindowRenderer::cleanup(); }

        VideoWindowRenderer(const VideoWindowRenderer &) = delete;

        VideoWindowRenderer &operator=(const VideoWindowRenderer &) = delete;

        VideoWindowRenderer(VideoWindowRenderer &&) = delete;

        VideoWindowRenderer &operator=(VideoWindowRenderer &&) = delete;

    protected:
        void init() override {
            const auto swapchainImageContextGetter = [this] {
                const auto &swapchain = wc.getSwapchain();
                return vkh::ImageContext::fromSwapchain(wc.core, swapchain);
            };
            descriptorStorage = std::make_unique<SharedDescriptorStorage>(engine, wc);
            computeCombine2Map =
                    vkh::ComputePipelineConfigurator::createComputePipeline<CPCCombine2Map>(configurators,
                                                                                                    engine, wc);

            computeImageRGBA2BGRA = vkh::ComputePipelineConfigurator::createComputePipeline<CPCImageRGBA2BGRA>(
                    configurators, engine, wc);
            computeBoxBlur =
                    vkh::ComputePipelineConfigurator::createComputePipeline<CPCBoxBlur>(configurators, engine, wc);
            computeLightRays =
                    vkh::ComputePipelineConfigurator::createComputePipeline<CPCLightRays>(configurators, engine, wc);

            rcStatic2 = vkh::RenderContextUtils::attachRenderContext<RenderGraphStatic2Image>(
                    &rgStatic2, configurators, engine, wc, [this] { return videoExtent; }, swapchainImageContextGetter);
            rcDownsample = vkh::RenderContextUtils::attachRenderContext<RenderGraphDownsampleForBlur>(
                    &rgDownsample, configurators, engine, wc,
                    [this] { return RendererUtils::getBlurredImageExtent(videoExtent, 1); },
                    swapchainImageContextGetter);
            rc2 = vkh::RenderContextUtils::attachRenderContext<RenderGraph2>(
                    &rg2, configurators, engine, wc, [this] { return videoExtent; }, swapchainImageContextGetter);
            rc3 = vkh::RenderContextUtils::attachRenderContext<RenderGraph3>(
                    &rg3, configurators, engine, wc, [this] { return videoExtent; }, swapchainImageContextGetter);
            rc4 = vkh::RenderContextUtils::attachRenderContext<RenderGraph4>(
                    &rg4, configurators, engine, wc, [this] { return videoExtent; }, swapchainImageContextGetter);
            rcPresent = vkh::RenderContextUtils::attachRenderContext<RenderGraphPresent>(
                    &rgPresent, configurators, engine, wc, [this] { return wc.getSwapchain().getSwapchainExtent(); },
                    swapchainImageContextGetter);

            finishPipelineInitialization();
        }

        void beforeCmdRender() override {
            descriptorStorage->time->setTimeManually(currentSec, frameIndex);
            descriptorStorage->surface->set(settings.shader.surface, 1, {}, frameIndex);
            descriptorStorage->edgeGlow->set(settings.shader.edgeGlow, 1, frameIndex);
            descriptorStorage->video->setCurrentFrame(currentFrame, frameIndex);
            computeBoxBlur->setBlurInfo(CPCBoxBlur::DESC_INDEX_BLUR_TARGET_FOG, settings.shader.fog.radius,
                                        frameIndex);
            computeBoxBlur->setBlurInfo(CPCBoxBlur::DESC_INDEX_BLUR_TARGET_BLOOM, settings.shader.bloom.radius,
                                        frameIndex);
        }


        void cmdRender(const uint32_t swapchainImageIndex) override {
            const auto cbh = wc.getCommandBufferGroup().getCommandBuffer(frameIndex).getCommandBufferHandle();
            const auto mfg = [this](const uint32_t index) {
                return wc.getSharedImageContext().getImageContextMF(index)[frameIndex].image;
            };
            if (isStaticImages) {
                vkh::RenderPassFullscreenRecorder::cmdFullscreenInternalRenderPass(wc, *rcStatic2, frameIndex);

                vkh::BarrierUtils::cmdImageMemoryBarrier(
                        cbh, mfg(SharedImageContextIndices::MF_MAIN_RENDER_IMAGE_SECONDARY), VK_ACCESS_SHADER_WRITE_BIT,
                        VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0,
                        1, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
            } else {
                vkh::BarrierUtils::cmdImageMemoryBarrier(
                        cbh, mfg(SharedImageContextIndices::MF_MAIN_RENDER_IMAGE_PRIMARY), 0, VK_ACCESS_SHADER_READ_BIT,
                        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
                // [BARRIER] Init image

                computeCombine2Map->cmdRender(cbh, frameIndex, {});

                // [IN] EXTERNAL
                // [OUT] SSBO (Iteration Buffer)
                // [OUT] PRIMARY


                const auto &outputBuffer =
                        computeCombine2Map->getDescriptor(CPCCombine2Map::SET_OUTPUT_ITERATION)
                                .get<vkh::ShaderStorage>(
                                        0, SharedDescriptorTemplate::DescIteration::BINDING_SSBO_ITERATION_MATRIX)
                                .getBufferContext();

                vkh::BarrierUtils::cmdBufferMemoryBarrier(cbh, VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                                                          outputBuffer.buffer, 0, outputBuffer.bufferSize,
                                                          VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                                          VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);

                const auto &outputModularBuffer = descriptorStorage->iteration->getModularIterationBuffer();
                vkh::BarrierUtils::cmdBufferMemoryBarrier(
                        cbh, VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, outputModularBuffer.buffer, 0,
                        outputModularBuffer.bufferSize, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
                vkh::BarrierUtils::cmdImageMemoryBarrier(
                        cbh, mfg(SharedImageContextIndices::MF_MAIN_RENDER_IMAGE_PRIMARY), VK_ACCESS_SHADER_WRITE_BIT,
                        VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0,
                        1, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);

                // [BARRIER] SSBO (Result Iteration Buffer)
                // [BARRIER] PRIMARY (Result Image)

                vkh::RenderPassFullscreenRecorder::cmdFullscreenInternalRenderPass(wc, *rc2, frameIndex);

                // [IN] SSBO (Iteration Buffer)
                // [IN] SECONDARY
                // [SUBPASS OUT] PRIMARY (stripe)
                // [SUBPASS IN] PRIMARY
                // [SUBPASS OUT] SECONDARY (slope)
                // [SUBPASS IN] SECONDARY
                // [OUT] PRIMARY (color)

                vkh::BarrierUtils::cmdSynchronizeImageWriteToRead(
                        cbh, mfg(SharedImageContextIndices::MF_MAIN_RENDER_IMAGE_PRIMARY),
                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
                // [BARRIER] PRIMARY

                rgDownsample->descIndexer = RenderGraphDownsampleForBlur::DescIndexer::FOG;
                vkh::RenderPassFullscreenRecorder::cmdFullscreenInternalRenderPass(wc, *rcDownsample, frameIndex);

                // [IN] PRIMARY
                // [OUT] DOWNSAMPLED_PRIMARY

                vkh::BarrierUtils::cmdSynchronizeImageWriteToRead(
                        cbh, mfg(SharedImageContextIndices::MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_PRIMARY),
                        VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);

                // [BARRIER] DOWNSAMPLED_PRIMARY

                computeBoxBlur->cmdGaussianBlur(frameIndex, CPCBoxBlur::DESC_INDEX_BLUR_TARGET_FOG);

                // [IN] DOWNSAMPLED_PRIMARY
                // [OUT] DOWNSAMPLED_SECONDARY

                vkh::BarrierUtils::cmdSynchronizeImageWriteToRead(
                        cbh, mfg(SharedImageContextIndices::MF_MAIN_RENDER_IMAGE_PRIMARY),
                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
                vkh::BarrierUtils::cmdImageMemoryBarrier(
                        cbh, mfg(SharedImageContextIndices::MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_SECONDARY),
                        VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_GENERAL,
                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
                // [BARRIER] PRIMARY
                // [BARRIER] DOWNSAMPLED_SECONDARY

                vkh::RenderPassFullscreenRecorder::cmdFullscreenInternalRenderPass(wc, *rc3, frameIndex);

                // [IN] PRIMARY
                // [IN] DOWNSAMPLED_SECONDARY
                // [PRESERVED SUBPASS OUT] SECONDARY
                // [SUBPASS IN] SECONDARY
                // [OUT] PRIMARY (Threshold Masked)

                vkh::BarrierUtils::cmdSynchronizeImageWriteToRead(
                        cbh, mfg(SharedImageContextIndices::MF_MAIN_RENDER_IMAGE_PRIMARY),
                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);

                // [BARRIER] PRIMARY

                rgDownsample->descIndexer = RenderGraphDownsampleForBlur::DescIndexer::BLOOM;
                vkh::RenderPassFullscreenRecorder::cmdFullscreenInternalRenderPass(wc, *rcDownsample, frameIndex);
                // [IN] PRIMARY
                // [OUT] DOWNSAMPLED_PRIMARY

                vkh::BarrierUtils::cmdSynchronizeImageWriteToRead(
                        cbh, mfg(SharedImageContextIndices::MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_PRIMARY),
                        VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                        VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
                // [BARRIER] DOWNSAMPLED_PRIMARY

                computeLightRays->cmdLightRays(frameIndex);
                computeBoxBlur->cmdGaussianBlur(frameIndex, CPCBoxBlur::DESC_INDEX_BLUR_TARGET_BLOOM);

                // [IN] DOWNSAMPLED_PRIMARY
                // [OUT] DOWNSAMPLED_SECONDARY
                // [OUT] DOWNSAMPLED_LIGHT_RAYS

                vkh::BarrierUtils::cmdSynchronizeImageWriteToRead(
                        cbh, mfg(SharedImageContextIndices::MF_MAIN_RENDER_IMAGE_SECONDARY),
                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
                vkh::BarrierUtils::cmdImageMemoryBarrier(
                        cbh, mfg(SharedImageContextIndices::MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_SECONDARY),
                        VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_GENERAL,
                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
                vkh::BarrierUtils::cmdImageMemoryBarrier(
                        cbh, mfg(SharedImageContextIndices::MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_LIGHT_RAYS),
                        VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_GENERAL,
                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);

                // [BARRIER] SECONDARY
                // [BARRIER] DOWNSAMPLED_SECONDARY
                // [BARRIER] DOWNSAMPLED_LIGHT_RAYS


                vkh::RenderPassFullscreenRecorder::cmdFullscreenInternalRenderPass(wc, *rc4, frameIndex);

                // [IN] SECONDARY
                // [IN] DOWNSAMPLED_SECONDARY
                // [IN] DOWNSAMPLED_LIGHT_RAYS
                // [OUT] SECONDARY

                vkh::BarrierUtils::cmdSynchronizeImageWriteToRead(
                        cbh, mfg(SharedImageContextIndices::MF_MAIN_RENDER_IMAGE_SECONDARY),
                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
            }


            // [BARRIER] SECONDARY

            computeImageRGBA2BGRA->cmdRender(cbh, frameIndex, {});

            vkh::RenderPassFullscreenRecorder::cmdFullscreenForSwapchainRenderPass(wc, *rcPresent, frameIndex,
                                                                                   swapchainImageIndex);

            // [IN] SECONDARY
            // [OUT] EXTERNAL
        }

        void cleanup() override {
            // noop
        }
    };
} // namespace merutilm::rff2
