//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#include "VideoEncoder.hpp"

#include "OpenCvVideoEncoder.hpp"
#ifdef RFF_USE_NVENC
#include "NvencVideoEncoder.hpp"
#endif

namespace merutilm::rff2 {
    std::unique_ptr<VideoEncoder> VideoEncoder::create(const VideoEncoderInfo &info) {
#ifdef RFF_USE_NVENC
        try {
            return std::make_unique<NvencVideoEncoder>(info);
        } catch (const std::exception &e) {
            vkh::logger::log("NVENC is not available, using OpenCV instead : {}", e.what());
        }
#else
        vkh::logger::log("Built without FFmpeg, using OpenCV instead of NVENC");
#endif
        auto encoder = std::make_unique<OpenCvVideoEncoder>(info);
        return encoder->isOpened() ? std::move(encoder) : nullptr;
    }
} // namespace merutilm::rff2
