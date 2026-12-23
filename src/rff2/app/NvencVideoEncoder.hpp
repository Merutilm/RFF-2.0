//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include "CudaApi.hpp"
#include "VideoEncoder.hpp"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/hwcontext.h>
}

namespace merutilm::rff2 {
    /**
     * Encodes the frame by the GPU. The buffer of Vulkan is shared with CUDA, so the frame is not copied to the host.
     */
    class NvencVideoEncoder final : public VideoEncoder {
        /** Calls the functions of CUDA in the context of FFmpeg. */
        struct ScopedContext {
            const CudaApi &api;

            explicit ScopedContext(const CudaApi &api, const AVBufferRef *device);

            ~ScopedContext();

            ScopedContext(const ScopedContext &) = delete;

            ScopedContext &operator=(const ScopedContext &) = delete;

            ScopedContext(ScopedContext &&) = delete;

            ScopedContext &operator=(ScopedContext &&) = delete;
        };

        /** The memory of Vulkan which is mapped to CUDA. */
        struct SharedMemory {
            const CudaApi &api;
            const AVBufferRef *device;
            CudaApi::ExternalMemory memory = nullptr;
            CudaApi::DevicePtr ptr = 0;

            explicit SharedMemory(const CudaApi &api, const AVBufferRef *device, vkh::Core &core,
                                  const vkh::BufferContext &buffer);

            ~SharedMemory();

            SharedMemory(const SharedMemory &) = delete;

            SharedMemory &operator=(const SharedMemory &) = delete;

            SharedMemory(SharedMemory &&) = delete;

            SharedMemory &operator=(SharedMemory &&) = delete;

        private:
            void import(vkh::Core &core, const vkh::BufferContext &buffer);

            void release() const;
        };

        struct Deleter {
            void operator()(AVBufferRef *ref) const { av_buffer_unref(&ref); }
            void operator()(AVCodecContext *context) const { avcodec_free_context(&context); }
            void operator()(AVPacket *packet) const { av_packet_free(&packet); }
            void operator()(AVFrame *frame) const { av_frame_free(&frame); }
            void operator()(AVFormatContext *context) const;
        };

        // H.264 of NVENC does not support the larger one
        static constexpr uint32_t MAX_H264_SIZE = 4096;
        static constexpr int FRAME_COUNT = 4; // frames which NVENC can hold at the same time

        // destroyed in reverse order. The encoder must be destroyed first, and the device must be destroyed last
        const CudaApi api;
        const int width;
        const int height;
        const size_t srcPitch;
        std::unique_ptr<AVBufferRef, Deleter> device;
        std::unique_ptr<SharedMemory> sharedMemory;
        std::unique_ptr<AVBufferRef, Deleter> frames;
        std::unique_ptr<AVFormatContext, Deleter> format;
        std::unique_ptr<AVCodecContext, Deleter> codec;
        std::unique_ptr<AVPacket, Deleter> packet;
        AVStream *stream = nullptr;
        int64_t frameCount = 0;

    public:
        /** @throw std::exception if NVENC is not available. The file is created after everything else is prepared */
        explicit NvencVideoEncoder(const VideoEncoderInfo &info);

        ~NvencVideoEncoder() override = default;

        NvencVideoEncoder(const NvencVideoEncoder &) = delete;

        NvencVideoEncoder &operator=(const NvencVideoEncoder &) = delete;

        NvencVideoEncoder(NvencVideoEncoder &&) = delete;

        NvencVideoEncoder &operator=(NvencVideoEncoder &&) = delete;

        [[nodiscard]] bool write() override;

        bool finish() override;

    private:
        void initDevice(vkh::Core &core);

        void initFrames();

        void initCodec(float fps, uint16_t quality);

        void initFile(const std::filesystem::path &path);

        /** Copies the frame of Vulkan to the frame of the encoder. */
        void copyFrame(const AVFrame &dst) const;

        /** @param frame null to flush */
        void encode(const AVFrame *frame);

        /** @throw vkh::exception_invalid_state if the result is negative */
        static int check(int result, const char *name);
    };
} // namespace merutilm::rff2
