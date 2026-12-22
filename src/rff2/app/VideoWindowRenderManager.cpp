//
// Created by Merutilm on 2025-09-06.
// Modified by Claude Opus 5.6 on 2026-12-22.
//

#include "VideoWindowRenderManager.hpp"

#include "../vulkan/RenderGraphPresentPrepareImgui.hpp"
#include "opencv2/imgproc.hpp"
#include "vulkan-helper/engine/executor/ScopedCommandBufferExecutor.hpp"
#include "vulkan-helper/util/BufferImageContextUtils.hpp"

namespace merutilm::rff2 {
    VideoWindowRenderManager::VideoWindowRenderManager(vkh::Engine &engine, vkh::WindowContext &wc, const VkExtent2D &videoExtent,
                                       const Settings &targetSettings) :
        EngineHandler(engine), wc(wc), videoExtent(videoExtent), targetSettings(targetSettings) {
        VideoWindowRenderManager::init();
    }

    VideoWindowRenderManager::~VideoWindowRenderManager() { VideoWindowRenderManager::cleanup(); }


    void VideoWindowRenderManager::applyCurrentDynamicMap(const RFFDynamicMapBinary &normal, const RFFDynamicMapBinary &zoomed,
                                                  const double currentFrame) const {
        wc.core.getLogicalDevice().waitDeviceIdle();
        auto &normalI = normal.logIterations;
        if (currentFrame < 1) {
            const std::vector<double> zoomedDefault(normalI.size());
            renderer->computeCombine2Map->setAllLogIterations(normalI, zoomedDefault);
        } else {
            auto &zoomedI = zoomed.logIterations;
            renderer->computeCombine2Map->setAllLogIterations(normalI, zoomedI);
        }

        if (!targetSettings.fractal.perturbation.modularIteration) {
            renderer->descriptorStorage->iteration->setModularLengths({});
            return;
        }

        renderer->computeCombine2Map->setAllModularIterations(generateModular(normal, normalI.size()),
                                                              generateModular(zoomed, normalI.size()));
        renderer->descriptorStorage->iteration->setModularLengths(
                ModularIterationKey::from(targetSettings.shader).lengths);
    }

    std::vector<double> VideoWindowRenderManager::generateModular(const RFFDynamicMapBinary &map,
                                                                  const size_t len) const {
        std::vector<double> result(len * MODULAR_CHANNELS);
        if (map.logIterations.size() != len)
            return result; // no zoomed map

        std::array<std::span<double>, MODULAR_CHANNELS> out;
        for (size_t i = 0; i < MODULAR_CHANNELS; ++i) {
            out[i] = std::span(result).subspan(i * len, len);
        }
        ModularIteration(ModularIterationKey::from(targetSettings.shader), map.periodMat)
                .computeAll(out, map.width, map.height, map.logIterations, map.iterations,
                            map.hasRawIterations() ? map.periodMat.levels() : 0, map.decIterations,
                            map.logMaxIteration);
        return result;
    }

    void VideoWindowRenderManager::setMaxIterationDynamic(const double logMaxIteration) const {
        renderer->descriptorStorage->iteration->setLogMaxIteration(logMaxIteration);
        renderer->descriptorStorage->iteration->applyLogMaxIteration();
    }

    void VideoWindowRenderManager::applyShader() const {
        engine.getCore().getLogicalDevice().waitDeviceIdle();
        //shared
        renderer->descriptorStorage->palette->set(targetSettings.shader.palette);
        renderer->descriptorStorage->stripe->set(targetSettings.shader.stripe);
        renderer->descriptorStorage->color->set(targetSettings.shader.color);
        renderer->descriptorStorage->fog->set(targetSettings.shader.fog);
        renderer->descriptorStorage->bloom->set(targetSettings.shader.bloom);
        renderer->descriptorStorage->noiseReduction->set(targetSettings.shader.noiseReduction);
        renderer->descriptorStorage->video->setDefaultZoomIncrement(targetSettings.video.data.defaultZoomIncrement);

        //unique
        const bool useModular = targetSettings.fractal.perturbation.modularIteration;
        renderer->computeCombine2Map->set2MapSize(videoExtent, useModular);
        renderer->descriptorStorage->iteration->resetModularBuffer(videoExtent.width, videoExtent.height, useModular);
    }

    void VideoWindowRenderManager::setTime(const double currentSec) const { renderer->currentSec = currentSec; }


    void VideoWindowRenderManager::setCurrentFrame(const double currentFrame) const { renderer->currentFrame = currentFrame; }

    void VideoWindowRenderManager::setStatic(const bool isStatic) const { renderer->isStaticImages = isStatic; }

    void VideoWindowRenderManager::setMap(RFFMapBinary *normal, RFFMapBinary *zoomed) {
        this->normal = normal;
        this->zoomed = zoomed;
    }

    void VideoWindowRenderManager::applyCurrentStaticImage(const cv::Mat &normal, const cv::Mat &zoomed) const {
        wc.core.getLogicalDevice().waitDeviceIdle();
        renderer->rgStatic2->static2Image->setImages(normal, zoomed);
    }


    void VideoWindowRenderManager::initRenderer() {
        renderer = std::make_unique<VideoWindowRenderer>(engine, wc, targetSettings, videoExtent);
        applySize();
        applyShader();
    }

    void VideoWindowRenderManager::applySize() const {
        auto [sWidth, sHeight] = wc.getSwapchain().getSwapchainExtent();
        auto [bWidth, bHeight] = RendererUtils::getBlurredImageExtent(videoExtent, 1);

        for (const auto &sp: renderer->configurators) {
            sp->renderContextRefreshed();
        }

        renderer->rgDownsample->downsample->setRescaledResolution(GPCDownsampleForBlur::DESC_INDEX_RESAMPLE_IMAGE_FOG, {bWidth, bHeight});
        renderer->rgDownsample->downsample->setRescaledResolution(GPCDownsampleForBlur::DESC_INDEX_RESAMPLE_IMAGE_BLOOM, {bWidth, bHeight});
        renderer->rgPresent->present->setRescaledResolution({sWidth, sHeight});
    }



    void VideoWindowRenderManager::refreshSharedImgContext() const {
        using namespace SharedImageContextIndices;

        auto &sharedImg = wc.getSharedImageContext();
        sharedImg.cleanupContexts();

        auto iiiGetter = [](const VkExtent2D extent, const VkFormat format, const VkImageUsageFlags usage) {
            return vkh::ImageInitInfo{
                    .imageType = VK_IMAGE_TYPE_2D,
                    .imageViewType = VK_IMAGE_VIEW_TYPE_2D,
                    .imageFormat = format,
                    .extent = VkExtent3D{extent.width, extent.height, 1},
                    .useMipmap = VK_FALSE,
                    .arrayLayers = 1,
                    .samples = VK_SAMPLE_COUNT_1_BIT,
                    .imageTiling = VK_IMAGE_TILING_OPTIMAL,
                    .usage = usage,
                    .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                    .properties = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            };
        };
        const auto blurredImageExtent = RendererUtils::getBlurredImageExtent(videoExtent, 1);

        sharedImg.appendMultiframeImageContext(
                MF_MAIN_RENDER_IMAGE_PRIMARY,
                iiiGetter(videoExtent, VK_FORMAT_R8G8B8A8_UNORM,
                          VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT |
                                  VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT));
        sharedImg.appendMultiframeImageContext(
                MF_MAIN_RENDER_IMAGE_SECONDARY,
                iiiGetter(videoExtent, VK_FORMAT_R8G8B8A8_UNORM,
                          VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT |
                                  VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                                  VK_IMAGE_USAGE_STORAGE_BIT));
        sharedImg.appendMultiframeImageContext(
                MF_MAIN_RENDER_IMAGE_DEPTH,
                iiiGetter(videoExtent, VK_FORMAT_D32_SFLOAT, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT));
        sharedImg.appendMultiframeImageContext(MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_PRIMARY,
                                               iiiGetter(blurredImageExtent, VK_FORMAT_R8G8B8A8_UNORM,
                                                         VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                                                                 VK_IMAGE_USAGE_SAMPLED_BIT |
                                                                 VK_IMAGE_USAGE_STORAGE_BIT));
        sharedImg.appendMultiframeImageContext(MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_SECONDARY,
                                               iiiGetter(blurredImageExtent, VK_FORMAT_R8G8B8A8_UNORM,
                                                         VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                                                                 VK_IMAGE_USAGE_SAMPLED_BIT |
                                                                 VK_IMAGE_USAGE_STORAGE_BIT));
    }


    void VideoWindowRenderManager::renderOnce() const {
        renderer->render();
    }

    double VideoWindowRenderManager::calculateLogZoom(const double defaultZoomIncrement, const double currentFrame) const {
        if (currentFrame < 1) {
            const double r = 1 - currentFrame;

            if (!normal->hasData()) {
                return 0;
            }

            const double z1 = normal->logZoom;
            return std::lerp(z1, z1 + std::log10(defaultZoomIncrement), r);
        }
        const auto f1 = static_cast<int32_t>(currentFrame); // it is smaller
        const auto f2 = f1 + 1;
        // frame size : f1 = 1x, f2 = 2x
        const double r = static_cast<double>(f2) - currentFrame;

        if (!zoomed->hasData() || !normal->hasData()) {
            return 0;
        }

        const double z1 = zoomed->logZoom;
        const double z2 = normal->logZoom;
        return std::lerp(z2, z1, r);
    }


    VideoBufferCache VideoWindowRenderManager::createImage() const {
        const uint32_t frameIndex = renderer->getFrameIndex();
        wc.getSyncObject().getFence(frameIndex).waitAndReset();
        const vkh::BufferContext &srcBuffer = renderer->computeImageRGBA2BGR->getBufferContext(frameIndex);
        vkh::BufferContext dstBuffer =
                vkh::BufferContext::createContext(wc.core, {
                                                                   .size = srcBuffer.bufferSize,
                                                                   .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                                                   .properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                                                                 VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                                                           });

        vkh::BufferContext::mapMemory(wc.core, dstBuffer);
        {
            vkh::ScopedCommandBufferExecutor executor(wc, wc.getCommandBufferGroup().getCommandBuffer(frameIndex),
                                                      wc.getSyncObject().getFence(frameIndex),
                                                      VK_NULL_HANDLE, VK_NULL_HANDLE);
            vkh::BufferImageContextUtils::cmdCopyBuffer(wc.getCommandBufferGroup().getCommandBuffer(frameIndex),
                                                        srcBuffer, dstBuffer);
        }
        wc.getSyncObject().getFence(frameIndex).wait();

        return VideoBufferCache(wc.core, std::move(dstBuffer), static_cast<int>(videoExtent.width),
                                static_cast<int>(videoExtent.height),
                                calculateLogZoom(targetSettings.video.data.defaultZoomIncrement, renderer->currentFrame));
    }

    void VideoWindowRenderManager::init() {
        refreshSharedImgContext();
        initRenderer();
    }

    void VideoWindowRenderManager::cleanup() { engine.getCore().getLogicalDevice().waitDeviceIdle(); }
} // namespace merutilm::rff2