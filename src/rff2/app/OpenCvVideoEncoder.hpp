//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include "VideoEncoder.hpp"
#include "opencv2/videoio.hpp"

namespace merutilm::rff2 {
    /** Copies the frame to the host, and encodes it by the CPU. It is available on every device. */
    class OpenCvVideoEncoder final : public VideoEncoder {
        vkh::WindowContext &wc;
        const vkh::BufferContext &frame;
        vkh::BufferContext hostFrame;
        cv::Mat bgraImage; // refers the memory of hostFrame
        cv::Mat bgrImage;
        cv::VideoWriter writer;

    public:
        explicit OpenCvVideoEncoder(const VideoEncoderInfo &info);

        ~OpenCvVideoEncoder() override;

        OpenCvVideoEncoder(const OpenCvVideoEncoder &) = delete;

        OpenCvVideoEncoder &operator=(const OpenCvVideoEncoder &) = delete;

        OpenCvVideoEncoder(OpenCvVideoEncoder &&) = delete;

        OpenCvVideoEncoder &operator=(OpenCvVideoEncoder &&) = delete;

        [[nodiscard]] bool isOpened() const { return writer.isOpened(); }

        [[nodiscard]] bool write() override;

        bool finish() override;
    };
} // namespace merutilm::rff2
