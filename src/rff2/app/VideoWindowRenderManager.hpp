//
// Created by Merutilm on 2025-09-06.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once

#include "../settings/Settings.h"
#include "VideoKeyframe.hpp"
#include "VideoWindowRenderer.hpp"
#include "vulkan-helper/handle/EngineHandler.hpp"

namespace merutilm::rff2 {
    class VideoWindowRenderManager final : vkh::EngineHandler {

        vkh::WindowContext &wc;
        const RFFMapBinary *normal = nullptr;
        const RFFMapBinary *zoomed = nullptr;
        const VkExtent2D videoExtent;
        const Settings &targetSettings;
        std::unique_ptr<VideoWindowRenderer> renderer = nullptr;
        std::shared_ptr<VideoKeyframe> keyframe = nullptr; // empty if the images are static

    public:
        explicit VideoWindowRenderManager(vkh::Engine &engine, vkh::WindowContext &wc, const VkExtent2D &videoExtent, const Settings &targetSettings);

        ~VideoWindowRenderManager() override;

        VideoWindowRenderManager(const VideoWindowRenderManager &) = delete;

        VideoWindowRenderManager &operator=(const VideoWindowRenderManager &) = delete;

        VideoWindowRenderManager(VideoWindowRenderManager &&) = delete;

        VideoWindowRenderManager &operator=(VideoWindowRenderManager &&) = delete;

        /**
         * Uploads the maps, and releases the modular iterations which are not used by the next keyframe. The normal map is
         * not uploaded if it is the zoomed map of the current keyframe.
         */
        void applyKeyframe(std::shared_ptr<VideoKeyframe> newKeyframe);

        /** Interpolates the automatic intervals of two maps. */
        void applyAutoInterval(double currentFrame, double currentSec) const;

        void setMaxIterationDynamic(double logMaxIteration) const;

        void applyShader() const;

        void setTime(double currentSec) const;

        void setCurrentFrame(double currentFrame) const;

        void setStatic(bool isStatic) const;

        void setMap(const RFFMapBinary *normal, const RFFMapBinary *zoomed);

        void applyCurrentStaticImage(const cv::Mat &normal, const cv::Mat &zoomed) const;

        void initRenderer();

        void applySize() const;

        void refreshSharedImgContext() const;

        void renderOnce() const;

        [[nodiscard]] const VideoWindowRenderer &getRenderer() const {
            return *renderer;
        }

        [[nodiscard]] vkh::WindowContext &getWindowContext() const {
            return wc;
        }

        [[nodiscard]] double calculateLogZoom(double defaultZoomIncrement, double currentFrame) const;

        /** Waits until the frame rendered by renderOnce() is finished. */
        void waitFrame() const;

        /** See CPCImageRGBA2BGRA::setTextMask() */
        void setTextMask(const cv::Mat &mask) const;

        /** The frame to be encoded. waitFrame() must be called before it is used */
        [[nodiscard]] const vkh::BufferContext &getFrameBuffer() const {
            return renderer->computeImageRGBA2BGRA->getOutputBuffer();
        }

    protected:

        void init() override;

        void cleanup() override;
    };
}