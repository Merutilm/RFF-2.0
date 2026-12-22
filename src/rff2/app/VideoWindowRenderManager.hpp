//
// Created by Merutilm on 2025-09-06.
// Modified by Claude Opus 5.6 on 2026-12-22.
//

#pragma once

#include "../io/RFFDynamicMapBinary.hpp"
#include "../settings/Settings.h"
#include "VideoBufferCache.hpp"
#include "VideoWindowRenderer.hpp"
#include "../calc/exponent.hpp"
#include "vulkan-helper/handle/EngineHandler.hpp"

namespace merutilm::rff2 {
    class VideoWindowRenderManager final : vkh::EngineHandler {

        vkh::WindowContext &wc;
        RFFMapBinary *normal = nullptr;
        RFFMapBinary *zoomed = nullptr;
        const VkExtent2D videoExtent;
        const Settings &targetSettings;
        std::unique_ptr<VideoWindowRenderer> renderer = nullptr;

    public:
        explicit VideoWindowRenderManager(vkh::Engine &engine, vkh::WindowContext &wc, const VkExtent2D &videoExtent, const Settings &targetSettings);

        ~VideoWindowRenderManager() override;

        VideoWindowRenderManager(const VideoWindowRenderManager &) = delete;

        VideoWindowRenderManager &operator=(const VideoWindowRenderManager &) = delete;

        VideoWindowRenderManager(VideoWindowRenderManager &&) = delete;

        VideoWindowRenderManager &operator=(VideoWindowRenderManager &&) = delete;

        void applyCurrentDynamicMap(const RFFDynamicMapBinary &normal, const RFFDynamicMapBinary &zoomed, double currentFrame) const;

        [[nodiscard]] std::vector<double> generateModular(const RFFDynamicMapBinary &map, size_t len) const;

        void setMaxIterationDynamic(double logMaxIteration) const;

        void applyShader() const;

        void setTime(double currentSec) const;

        void setCurrentFrame(double currentFrame) const;

        void setStatic(bool isStatic) const;

        void setMap(RFFMapBinary *normal, RFFMapBinary *zoomed);

        void applyCurrentStaticImage(const cv::Mat &normal, const cv::Mat &zoomed) const;

        void initRenderer();

        void applySize() const;

        void refreshSharedImgContext() const;

        void renderOnce() const;

        [[nodiscard]] const VideoWindowRenderer &getRenderer() const {
            return *renderer;
        }

        [[nodiscard]] const vkh::WindowContext &getWindowContext() const {
            return wc;
        }

        [[nodiscard]] double calculateLogZoom(double defaultZoomIncrement, double currentFrame) const;

        [[nodiscard]] VideoBufferCache createImage() const;

    protected:

        void init() override;

        void cleanup() override;
    };
}