//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <filesystem>
#include <memory>

#include "vulkan-helper/engine/context/BufferContext.hpp"
#include "vulkan-helper/engine/context/WindowContext.hpp"

namespace merutilm::rff2 {
    struct VideoEncoderInfo {
        vkh::WindowContext &wc;
        const vkh::BufferContext &frame; // BGRA, rewritten by every frame
        VkExtent2D extent;
        float fps;
        uint16_t quality; // constant quality of NVENC
        std::filesystem::path path;
    };

    /** Stores the frames in the buffer of the GPU to the video file. */
    class VideoEncoder {
    public:
        VideoEncoder() = default;

        virtual ~VideoEncoder() = default;

        VideoEncoder(const VideoEncoder &) = delete;

        VideoEncoder &operator=(const VideoEncoder &) = delete;

        VideoEncoder(VideoEncoder &&) = delete;

        VideoEncoder &operator=(VideoEncoder &&) = delete;

        /** Uses NVENC, or OpenCV if it is not available. @return null if the file cannot be opened */
        [[nodiscard]] static std::unique_ptr<VideoEncoder> create(const VideoEncoderInfo &info);

        /**
         * Appends the current frame. The rendering must be finished, and the buffer can be rewritten after this call.
         * @return false if it is failed
         */
        [[nodiscard]] virtual bool write() = 0;

        /** Completes the file. The frames written before the failure are also saved. @return false if it is failed */
        virtual bool finish() = 0;
    };
} // namespace merutilm::rff2
