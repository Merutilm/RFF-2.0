//
// Created by Merutilm on 2025-09-06.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#include "VideoWindowRenderManager.hpp"

#include "../vulkan/RenderGraphPresentPrepareImgui.hpp"

namespace merutilm::rff2 {
    VideoWindowRenderManager::VideoWindowRenderManager(vkh::Engine &engine, vkh::WindowContext &wc, const VkExtent2D &videoExtent,
                                       const Settings &targetSettings) :
        EngineHandler(engine), wc(wc), videoExtent(videoExtent), targetSettings(targetSettings) {
        VideoWindowRenderManager::init();
    }

    VideoWindowRenderManager::~VideoWindowRenderManager() { VideoWindowRenderManager::cleanup(); }


    void VideoWindowRenderManager::applyKeyframe(std::shared_ptr<VideoKeyframe> newKeyframe) {
        wc.core.getLogicalDevice().waitDeviceIdle();
        const std::shared_ptr<VideoKeyframe> previous = std::exchange(keyframe, std::move(newKeyframe));
        const auto &[normalMap, zoomedMap] = std::tie(keyframe->normal, keyframe->zoomed);
        setMap(normalMap.map.get(), zoomedMap.map.get());

        CPCCombine2Map &combine = *renderer->computeCombine2Map;
        const bool continued = previous != nullptr && previous->zoomed.map == normalMap.map;
        if (continued)
            combine.moveZoomedToNormal();
        else
            combine.setLogIterations(false, normalMap.map->logIterations);
        combine.setLogIterations(true, keyframe->hasZoomed() ? std::span(zoomedMap.map->logIterations)
                                                             : std::span<const double>());

        const auto key = ModularIterationKey::from(targetSettings.shader);
        for (size_t i = 0; i < VIDEO_MODULAR_CHANNELS; ++i) {
            // the shader uses the next palette only if the interval of the palette is automatic
            if (i == NEXT_PALETTE_CHANNEL ? key.isDifference(static_cast<size_t>(ModularChannel::PALETTE))
                                          : key.isActive(i)) {
                if (!continued || previous->zoomed.modular[i] != normalMap.modular[i])
                    combine.setModularIterations(false, i, normalMap.getChannel(i));
                combine.setModularIterations(true, i, zoomedMap.getChannel(i));
            }
        }
        renderer->descriptorStorage->iteration->setModularLengths(key.lengths);
        keyframe->releaseModular();
        setMaxIterationDynamic(keyframe->getLogMaxIteration());
    }

    void VideoWindowRenderManager::applyAutoInterval(const double currentFrame, const double currentSec) const {
        // only the normal map is used if the frame is smaller than 1. The zoomed map is dominant at the integer frame.
        const double ratio = currentFrame < 1 ? 0 : 1 - (currentFrame - std::floor(currentFrame));
        const auto sources = AutoIntervalSources::from(targetSettings.shader);
        const auto key = ModularIterationKey::from(targetSettings.shader);
        AutoIntervals intervals;
        for (size_t i = 0; i < MODULAR_CHANNELS; ++i) {
            intervals[i] = AutoInterval::interpolate(sources[i].iterationColoring, keyframe->normal.intervals[i],
                                                     keyframe->zoomed.intervals[i], ratio, key.lengths[i]);
        }
        intervals.edgeGlow = AutoInterval::interpolate(sources.edgeGlow.iterationColoring,
                                                       keyframe->normal.intervals.edgeGlow,
                                                       keyframe->zoomed.intervals.edgeGlow, ratio,
                                                       key.lengths[static_cast<size_t>(ModularChannel::SLOPE)]);
        // the palette is not interpolated, because all colors between two maps would be displayed
        const auto &[palette, nextPalette] = std::tie(keyframe->palette, keyframe->nextPalette);
        intervals[static_cast<size_t>(ModularChannel::PALETTE)] = palette.interval;
        renderer->descriptorStorage->iteration->setAutoIntervals(intervals, sources, currentSec);
        // the levels are omitted only by the HNRE loop, and the map file cannot contain them
        renderer->descriptorStorage->iteration->setIterationUnit(0, 0);
        renderer->descriptorStorage->iteration->setPaletteDistribution(
                palette.distribution.ranks, palette.distribution.modular, targetSettings.shader.palette);
        const double paletteRatio = keyframe->getPaletteRatio(currentFrame);
        renderer->descriptorStorage->iteration->setNextPalette(nextPalette.distribution.ranks, nextPalette.interval,
                                                               paletteRatio,
                                                               sources[static_cast<size_t>(ModularChannel::PALETTE)].period);

        const auto createStrengths = [this](const VideoPalette &target) {
            const ShdPaletteSettings &shader = targetSettings.shader.palette;
            return target.distribution.createStrengths(shader, target.interval.isActive()
                                                                       ? target.interval.length
                                                                       : shader.iterationInterval);
        };
        std::vector<float> strengths = createStrengths(palette);
        const std::vector<float> nextStrengths = createStrengths(nextPalette);
        // the colors of the manual interval are not mixed, because both of them are the same except for the strengths
        for (size_t i = 0; i < strengths.size() && !palette.interval.isActive(); ++i) {
            strengths[i] = std::lerp(strengths[i], nextStrengths[i], static_cast<float>(paletteRatio));
        }
        renderer->descriptorStorage->iteration->setPaletteStrengths(std::move(strengths), nextStrengths);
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
        renderer->descriptorStorage->lightRays->set(targetSettings.shader.lightRays);
        renderer->descriptorStorage->toneMapping->set(targetSettings.shader.toneMapping);
        renderer->descriptorStorage->noiseReduction->set(targetSettings.shader.noiseReduction);
        renderer->descriptorStorage->video->setDefaultZoomIncrement(targetSettings.video.data.defaultZoomIncrement);

        //unique
        renderer->computeCombine2Map->set2MapSize(videoExtent);
        // the palette is already applied to the combined image
        renderer->descriptorStorage->iteration->resetModularBuffer(videoExtent.width, videoExtent.height,
                                                                   MODULAR_CHANNELS);
    }

    void VideoWindowRenderManager::setTime(const double currentSec) const { renderer->currentSec = currentSec; }


    void VideoWindowRenderManager::setCurrentFrame(const double currentFrame) const { renderer->currentFrame = currentFrame; }

    void VideoWindowRenderManager::setStatic(const bool isStatic) const { renderer->isStaticImages = isStatic; }

    void VideoWindowRenderManager::setMap(const RFFMapBinary *normal, const RFFMapBinary *zoomed) {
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
        sharedImg.appendMultiframeImageContext(MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_LIGHT_RAYS,
                                               iiiGetter(blurredImageExtent, VK_FORMAT_R8G8B8A8_UNORM,
                                                         VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT));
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


    void VideoWindowRenderManager::waitFrame() const {
        wc.getSyncObject().getFence(renderer->getFrameIndex()).wait();
    }

    void VideoWindowRenderManager::setTextMask(const cv::Mat &mask) const {
        renderer->computeImageRGBA2BGRA->setTextMask(mask);
    }

    void VideoWindowRenderManager::init() {
        refreshSharedImgContext();
        initRenderer();
    }

    void VideoWindowRenderManager::cleanup() { engine.getCore().getLogicalDevice().waitDeviceIdle(); }
} // namespace merutilm::rff2