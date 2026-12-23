//
// Created by Merutilm on 2025-09-06.
// Modified by Claude Opus 5.6 on 2026-12-23.
//
#include "VideoWindow.hpp"

#include "VideoEncoder.hpp"
#include "VideoKeyframeLoader.hpp"

#include "../io/RFFDynamicMapBinary.hpp"
#include "../io/RFFStaticMapBinary.hpp"
#include "../util/Utilities.h"
#include "IOUtilities.h"
#include "opencv2/opencv.hpp"

namespace merutilm::rff2 {
    VideoWindow::VideoWindow(RFF2 &app, const int width, const int height) :
        app(app), width(width), height(height) {
        VideoWindow::init();
    }

    VideoWindow::~VideoWindow() { VideoWindow::cleanup(); }

    void VideoWindow::createVideo(RFF2 &app, const std::filesystem::path &open,
                                  const std::filesystem::path &save, const Settings &settingsClone) {
        uint32_t imgWidth = 0;
        uint32_t imgHeight = 0;

        const bool isWindow = app.rootWindowContext->getWindow()->getWindow();


        if (!isWindow) {
            vkh::logger::log_err("Main window doesn't exist");
            return;
        }

        if (app.engine->isValidWindowContext(Constants::VulkanWindow::VIDEO_WINDOW_ATTACHMENT_INDEX)) {
            vkh::logger::log_err("Video processor already using");
            return;
        }


        if (settingsClone.video.data.isStatic) {
            const RFFStaticMapBinary targetMap = RFFStaticMapBinary::readByID(open, 1);
            if (!targetMap.hasData()) {
                vkh::logger::log_err("Cannot create video. There is no samples in the directory");
                return;
            }

            imgWidth = targetMap.width;
            imgHeight = targetMap.height;
        } else {
            const RFFDynamicMapBinary targetMap = RFFDynamicMapBinary::readByID(open, 1);
            if (!targetMap.hasData()) {
                vkh::logger::log_err("Cannot create video. There is no samples in the directory");
                return;
            }

            imgWidth = targetMap.width;
            imgHeight = targetMap.height;
        }


        const auto cw = static_cast<uint32_t>(std::min(imgWidth, 1280u));
        const auto ch = cw * imgHeight / imgWidth;
        auto window = VideoWindow(app, static_cast<int>(cw), static_cast<int>(ch));
        window.initScene(VkExtent2D{imgWidth, imgHeight}, settingsClone);
        auto &manager = *window.scene;
        GLFWwindow *handle = manager.getWindowContext().getWindow()->getWindow();

        const auto &[defaultZoomIncrement, isStatic] = settingsClone.video.data;
        const auto &[overZoom, showText, mps, _] = settingsClone.video.animation;
        const auto &[fps, quality] = settingsClone.video.exportation;


        const std::unique_ptr<VideoEncoder> encoder =
                VideoEncoder::create({.wc = manager.getWindowContext(),
                                      .frame = manager.getFrameBuffer(),
                                      .extent = {imgWidth, imgHeight},
                                      .fps = fps,
                                      .quality = quality,
                                      .path = save});

        if (encoder == nullptr) {
            vkh::logger::log_err("Cannot open file!!");
            return;
        }

        auto &[mutex, ratio, remainedTimeStr] = app.getVideoProgressInfo();
        const auto frameInterval = mps / fps;
        uint32_t maxNumber;
        if (isStatic) {
            IOUtilities::generateFilename(open, Constants::File::EXT_STATIC_MAP, &maxNumber);
        } else {
            IOUtilities::generateFilename(open, Constants::File::EXT_DYNAMIC_MAP, &maxNumber);
        }
        --maxNumber;

        const double minNumber = -overZoom;
        double currentFrame = maxNumber;
        double currentSec = 0;
        uint32_t currentID = UINT32_MAX;
        const double startSec = std::chrono::duration_cast<std::chrono::duration<double>>(
                                       std::chrono::high_resolution_clock::now().time_since_epoch())
                                       .count();

        VideoKeyframeLoader keyframeLoader(open, settingsClone);
        const auto getKeyframeID = [](const double frame) { return frame < 1 ? 0 : static_cast<uint32_t>(frame); };
        RFFStaticMapBinary zoomedStatic = RFFStaticMapBinary::DEFAULT;
        RFFStaticMapBinary normalStatic = RFFStaticMapBinary::DEFAULT;
        cv::Mat zoomedStaticImage = cv::Mat::zeros(static_cast<int>(imgHeight), static_cast<int>(imgWidth), CV_16UC4);
        cv::Mat normalStaticImage = cv::Mat::zeros(static_cast<int>(imgHeight), static_cast<int>(imgWidth), CV_16UC4);

        manager.setStatic(isStatic);

        bool encoded = true;
        while (encoded && currentFrame > minNumber && !glfwWindowShouldClose(handle)) {

            currentFrame -= frameInterval;
            currentSec += 1.0f / fps;
            manager.setCurrentFrame(currentFrame);
            if (const uint32_t id = getKeyframeID(currentFrame); id != currentID) {
                currentID = id;
                if (isStatic) {
                    zoomedStatic = id == 0 ? RFFStaticMapBinary::DEFAULT : RFFStaticMapBinary::readByID(open, id);
                    normalStatic = RFFStaticMapBinary::readByID(open, id + 1);
                    zoomedStaticImage = id == 0 ? cv::Mat(cv::Mat::zeros(static_cast<int>(imgHeight),
                                                                         static_cast<int>(imgWidth), CV_16UC4))
                                                : RFFStaticMapBinary::loadImageByID(open, id);
                    normalStaticImage = RFFStaticMapBinary::loadImageByID(open, id + 1);
                    manager.setMap(&normalStatic, &zoomedStatic);
                    manager.applyCurrentStaticImage(normalStaticImage, zoomedStaticImage);
                } else {
                    manager.applyKeyframe(keyframeLoader.get(id));
                    // reading the map is slow, so the next one is prepared while this keyframe is rendered
                    if (id > 0)
                        keyframeLoader.prepare(getKeyframeID(currentFrame - std::max(1.0f, frameInterval)));
                }
            }

            // the minimized window has no image to render, so waits until it is restored
            while (!manager.getWindowContext().getWindow()->canRenderNow() && !glfwWindowShouldClose(handle)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            if (glfwWindowShouldClose(handle))
                continue;

            if (!isStatic)
                manager.applyAutoInterval(currentFrame, currentSec);
            manager.setTime(currentSec);
            if (showText)
                manager.setTextMask(generateTextMask(manager.calculateLogZoom(defaultZoomIncrement, currentFrame),
                                                     static_cast<int>(imgWidth)));
            manager.renderOnce();
            manager.waitFrame();
            encoded = encoder->write();

            const double progressRatio =
                    (static_cast<double>(maxNumber) - currentFrame) / (static_cast<double>(maxNumber) + overZoom);
            const double spentSec = std::chrono::duration_cast<std::chrono::duration<double>>(
                                           std::chrono::high_resolution_clock::now().time_since_epoch())
                                           .count() -
                                   startSec;
            const auto remainedSec = static_cast<uint64_t>((1 - progressRatio) / progressRatio * spentSec);

            std::scoped_lock lock(mutex);
            ratio = progressRatio;
            remainedTimeStr = std::format("Processing... {:.2f}% [{}]", std::clamp(progressRatio, 0.0, 1.0) * 100,
                                              Utilities::formatTime(remainedSec));
        }

        encoded = encoder->finish() && encoded;
        app.engine->getCore().getLogicalDevice().waitDeviceIdle();
        if (encoded)
            vkh::logger::log("Render Finished!");
        else
            vkh::logger::log_err("Failed to encode the video!!");

        std::scoped_lock lock(mutex);
        ratio = 0;
    }


    cv::Mat VideoWindow::generateTextMask(const double logZoom, const int imgWidth) {
        const int xg = std::max(1, imgWidth / 72);
        const int yg = std::max(1, imgWidth / 192);
        const int loc = std::max(1, imgWidth / 40);
        const float size = std::max(1.0f, static_cast<float>(imgWidth) / 800);
        const int off = std::max(1, loc / 15);
        const int tkn = std::max(1, off / 2);

        const std::string zoomStr = std::format("Zoom : {}", Utilities::logToString(logZoom));
        int baseline = 0;
        const cv::Size textSize = cv::getTextSize(zoomStr, cv::FONT_HERSHEY_PLAIN, size, tkn, &baseline);
        const int margin = off + tkn;
        const cv::Size maskSize(xg + textSize.width + margin, loc + yg + baseline + margin);

        cv::Mat shadow = cv::Mat::zeros(maskSize, CV_8UC1);
        cv::Mat text = cv::Mat::zeros(maskSize, CV_8UC1);
        cv::putText(shadow, zoomStr, cv::Point(xg + off, loc + yg + off), cv::FONT_HERSHEY_PLAIN, size,
                    cv::Scalar(255));
        cv::putText(text, zoomStr, cv::Point(xg, loc + yg), cv::FONT_HERSHEY_PLAIN, size, cv::Scalar(255), tkn,
                    cv::LINE_AA);

        const cv::Mat empty = cv::Mat::zeros(maskSize, CV_8UC1);
        cv::Mat result;
        cv::merge(std::vector{shadow, text, empty, empty}, result);
        return result;
    }


    void VideoWindow::initScene(const VkExtent2D &videoExtent, const Settings &targetSettings) {

        vkh::WindowInitializerSettings wic{
                .framerate = 60,
                .name = "Video Window",
                .icon = "../res/icon.png",
                .widthInfo = {.min = 0, .max = GLFW_DONT_CARE, .first = width},
                .heightInfo = {.min = 0, .max = GLFW_DONT_CARE, .first = height},
                .resizable = false,
                .filedrop = false,
        };

        auto &videoWc =
                app.engine->attachWindowContext(std::move(wic), Constants::VulkanWindow::VIDEO_WINDOW_ATTACHMENT_INDEX);

        scene = std::make_unique<VideoWindowRenderManager>(*app.engine, videoWc, videoExtent, targetSettings);
    }

    void VideoWindow::init() {}


    void VideoWindow::cleanup() {
        app.engine->getCore().getLogicalDevice().waitDeviceIdle();
        scene = nullptr;
        app.engine->detachWindowContext(Constants::VulkanWindow::VIDEO_WINDOW_ATTACHMENT_INDEX);
    }
} // namespace merutilm::rff2
