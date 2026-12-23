//
// Created by Merutilm on 2025-09-06.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once


#include "../settings/Settings.h"
#include "RFF2.hpp"
#include "VideoWindowRenderManager.hpp"

namespace merutilm::rff2 {


    class VideoWindow final : public vkh::Handler{

        RFF2 &app;
        std::unique_ptr<VideoWindowRenderManager> scene = nullptr;
        const int width;
        const int height;


    public:
        explicit VideoWindow(RFF2 &app, int width, int height);

        ~VideoWindow() override;

        VideoWindow(const VideoWindow &) = delete;

        VideoWindow &operator=(const VideoWindow &) = delete;

        VideoWindow(VideoWindow &&) = delete;

        VideoWindow &operator=(VideoWindow &&) = delete;


        static void createVideo(RFF2 &app, const std::filesystem::path &open,
                                const std::filesystem::path &save, const Settings &settingsClone);

        /** @return CV_8UC4, the opacity of the shadow and the opacity of the text */
        [[nodiscard]] static cv::Mat generateTextMask(double logZoom, int imgWidth);

    protected:
        void initScene(const VkExtent2D &videoExtent, const Settings &targetSettings);

        void init() override;

        void cleanup() override;
    };
} // namespace merutilm::rff2