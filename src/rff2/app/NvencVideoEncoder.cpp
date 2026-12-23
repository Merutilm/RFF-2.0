//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#include "NvencVideoEncoder.hpp"

#include <algorithm>
#include <array>

#include "../constants/ExternalMemoryConstants.hpp"

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <vulkan/vulkan_win32.h>
#else
#include <unistd.h>
#endif

extern "C" {
#include <libavutil/opt.h>
}

namespace merutilm::rff2 {
    NvencVideoEncoder::ScopedContext::ScopedContext(const CudaApi &api, const AVBufferRef *device) : api(api) {
        const auto *context = reinterpret_cast<const AVHWDeviceContext *>(device->data);
        CudaApi::check(api.ctxPushCurrent(static_cast<const AVCUDADeviceContext *>(context->hwctx)->cuda_ctx),
                       "ctxPushCurrent");
    }

    NvencVideoEncoder::ScopedContext::~ScopedContext() { api.ctxPopCurrent(nullptr); }

    NvencVideoEncoder::SharedMemory::SharedMemory(const CudaApi &api, const AVBufferRef *device, vkh::Core &core,
                                                  const vkh::BufferContext &buffer) : api(api), device(device) {
        const ScopedContext context(api, device);
        import(core, buffer);
        const CudaApi::ExternalMemoryBufferDesc bufferDesc = {.offset = 0, .size = buffer.bufferSize};
        if (const auto result = api.externalMemoryGetMappedBuffer(&ptr, memory, &bufferDesc); result != 0) {
            release();
            CudaApi::check(result, "externalMemoryGetMappedBuffer");
        }
    }

    NvencVideoEncoder::SharedMemory::~SharedMemory() {
        const ScopedContext context(api, device);
        release();
    }

    void NvencVideoEncoder::SharedMemory::import(vkh::Core &core, const vkh::BufferContext &buffer) {
        const VkDevice logicalDevice = core.getLogicalDevice().getLogicalDeviceHandle();
        const auto getFunction = [&logicalDevice]<typename F>(F, const char *name) {
            const auto function = reinterpret_cast<F>(vkGetDeviceProcAddr(logicalDevice, name));
            if (function == nullptr)
                throw vkh::exception_init(std::format("{} does not exist", name));
            return function;
        };
        CudaApi::ExternalMemoryDesc desc = {.size = buffer.allocationSize, .flags = CudaApi::EXTERNAL_MEMORY_DEDICATED};
#ifdef _WIN32
        const VkMemoryGetWin32HandleInfoKHR info = {.sType = VK_STRUCTURE_TYPE_MEMORY_GET_WIN32_HANDLE_INFO_KHR,
                                                    .pNext = nullptr,
                                                    .memory = buffer.bufferMemory,
                                                    .handleType = Constants::ExternalMemory::HANDLE_TYPE};
        HANDLE handle = nullptr;
        if (getFunction(PFN_vkGetMemoryWin32HandleKHR{}, "vkGetMemoryWin32HandleKHR")(logicalDevice, &info, &handle) !=
            VK_SUCCESS)
            throw vkh::exception_init("Cannot export the memory of Vulkan");
        desc.type = CudaApi::EXTERNAL_MEMORY_OPAQUE_WIN32;
        desc.handle.win32 = {.handle = handle, .name = nullptr};
        const auto result = api.importExternalMemory(&memory, &desc);
        CloseHandle(handle);
#else
        const VkMemoryGetFdInfoKHR info = {.sType = VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR,
                                           .pNext = nullptr,
                                           .memory = buffer.bufferMemory,
                                           .handleType = Constants::ExternalMemory::HANDLE_TYPE};
        int fd = -1;
        if (getFunction(PFN_vkGetMemoryFdKHR{}, "vkGetMemoryFdKHR")(logicalDevice, &info, &fd) != VK_SUCCESS)
            throw vkh::exception_init("Cannot export the memory of Vulkan");
        desc.type = CudaApi::EXTERNAL_MEMORY_OPAQUE_FD;
        desc.handle.fd = fd;
        const auto result = api.importExternalMemory(&memory, &desc);
        // CUDA owns it if it is succeeded
        if (result != 0)
            close(fd);
#endif
        CudaApi::check(result, "importExternalMemory");
    }

    void NvencVideoEncoder::SharedMemory::release() const {
        if (ptr != 0)
            api.memFree(ptr);
        api.destroyExternalMemory(memory);
    }

    void NvencVideoEncoder::Deleter::operator()(AVFormatContext *context) const {
        avio_closep(&context->pb);
        avformat_free_context(context);
    }

    NvencVideoEncoder::NvencVideoEncoder(const VideoEncoderInfo &info) :
        // the chroma is stored for every 2x2 pixels
        width(static_cast<int>(info.extent.width & ~1u)), height(static_cast<int>(info.extent.height & ~1u)),
        srcPitch(static_cast<size_t>(info.extent.width) * 4) {
        if (!info.wc.core.getPhysicalDeviceLoader().isDeviceExtensionEnabled(Constants::ExternalMemory::EXTENSION))
            throw vkh::exception_init("The GPU cannot share the memory");
        initDevice(info.wc.core);
        sharedMemory = std::make_unique<SharedMemory>(api, device.get(), info.wc.core, info.frame);
        initFrames();
        initCodec(info.fps, info.quality);
        initFile(info.path);
        vkh::logger::log("Using {}", codec->codec->name);
    }

    bool NvencVideoEncoder::write() {
        try {
            const std::unique_ptr<AVFrame, Deleter> frame(av_frame_alloc());
            check(av_hwframe_get_buffer(frames.get(), frame.get(), 0), "av_hwframe_get_buffer");
            copyFrame(*frame);
            frame->pts = frameCount++;
            encode(frame.get());
            return true;
        } catch (const std::exception &e) {
            vkh::logger::log_err_silent("Failed to encode the frame : {}", e.what());
            return false;
        }
    }

    bool NvencVideoEncoder::finish() {
        try {
            encode(nullptr);
            check(av_write_trailer(format.get()), "av_write_trailer");
            return check(avio_closep(&format->pb), "avio_closep") >= 0;
        } catch (const std::exception &e) {
            vkh::logger::log_err_silent("Failed to complete the video : {}", e.what());
            return false;
        }
    }

    void NvencVideoEncoder::initDevice(vkh::Core &core) {
        VkPhysicalDeviceIDProperties id = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES, .pNext = nullptr};
        VkPhysicalDeviceProperties2 properties = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
                                                  .pNext = &id};
        vkGetPhysicalDeviceProperties2(core.getPhysicalDeviceLoader().getPhysicalDeviceHandle(), &properties);

        AVBufferRef *result = nullptr;
        check(av_hwdevice_ctx_create(&result, AV_HWDEVICE_TYPE_CUDA,
                                     std::to_string(api.findDevice(id.deviceUUID)).data(), nullptr, 0),
              "av_hwdevice_ctx_create");
        device.reset(result);
    }

    void NvencVideoEncoder::initFrames() {
        frames.reset(av_hwframe_ctx_alloc(device.get()));
        if (frames == nullptr)
            throw vkh::exception_init("av_hwframe_ctx_alloc");
        auto *context = reinterpret_cast<AVHWFramesContext *>(frames->data);
        context->format = AV_PIX_FMT_CUDA;
        context->sw_format = AV_PIX_FMT_BGR0;
        context->width = width;
        context->height = height;
        // allocated here, so OpenCV is used from the beginning if the VRAM is not enough
        context->initial_pool_size = FRAME_COUNT;
        check(av_hwframe_ctx_init(frames.get()), "av_hwframe_ctx_init");
    }

    void NvencVideoEncoder::initCodec(const float fps, const uint16_t quality) {
        const bool useH264 = static_cast<uint32_t>(std::max(width, height)) <= MAX_H264_SIZE;
        const char *name = useH264 ? "h264_nvenc" : "hevc_nvenc";
        const AVCodec *encoder = avcodec_find_encoder_by_name(name);
        if (encoder == nullptr)
            throw vkh::exception_init(std::format("FFmpeg is built without {}", name));
        codec.reset(avcodec_alloc_context3(encoder));

        constexpr int MAX_FPS_DENOMINATOR = 1001000;
        codec->width = width;
        codec->height = height;
        codec->framerate = av_d2q(fps, MAX_FPS_DENOMINATOR);
        codec->time_base = av_inv_q(codec->framerate);
        codec->pix_fmt = AV_PIX_FMT_CUDA;
        codec->hw_frames_ctx = av_buffer_ref(frames.get());
        codec->bit_rate = 0; // the size is determined by the quality
        codec->flags |= AV_CODEC_FLAG_GLOBAL_HEADER; // required by mp4
        if (!useH264)
            codec->codec_tag = MKTAG('h', 'v', 'c', '1'); // some players cannot open the default tag
        check(av_opt_set(codec->priv_data, "preset", "p5", 0), "preset");
        check(av_opt_set(codec->priv_data, "rc", "vbr", 0), "rc");
        check(av_opt_set_double(codec->priv_data, "cq", quality, 0), "cq");
        check(av_opt_set_int(codec->priv_data, "delay", FRAME_COUNT - 1, 0), "delay");
        check(avcodec_open2(codec.get(), encoder, nullptr), "avcodec_open2");
        packet.reset(av_packet_alloc());
    }

    void NvencVideoEncoder::initFile(const std::filesystem::path &path) {
        const std::u8string u8Path = path.u8string();
        const auto *url = reinterpret_cast<const char *>(u8Path.data());
        AVFormatContext *result = nullptr;
        check(avformat_alloc_output_context2(&result, nullptr, "mp4", url), "avformat_alloc_output_context2");
        format.reset(result);
        stream = avformat_new_stream(format.get(), nullptr);
        if (stream == nullptr)
            throw vkh::exception_init("avformat_new_stream");
        stream->time_base = codec->time_base;
        stream->avg_frame_rate = codec->framerate;
        check(avcodec_parameters_from_context(stream->codecpar, codec.get()), "avcodec_parameters_from_context");
        check(avio_open(&format->pb, url, AVIO_FLAG_WRITE), "avio_open");
        check(avformat_write_header(format.get(), nullptr), "avformat_write_header");
    }

    void NvencVideoEncoder::copyFrame(const AVFrame &dst) const {
        const ScopedContext context(api, device.get());
        const CudaApi::Memcpy2D copy = {.srcMemoryType = CudaApi::MEMORY_TYPE_DEVICE,
                                        .srcDevice = sharedMemory->ptr,
                                        .srcPitch = srcPitch,
                                        .dstMemoryType = CudaApi::MEMORY_TYPE_DEVICE,
                                        .dstDevice = reinterpret_cast<CudaApi::DevicePtr>(dst.data[0]),
                                        .dstPitch = static_cast<size_t>(dst.linesize[0]),
                                        .WidthInBytes = static_cast<size_t>(width) * 4,
                                        .Height = static_cast<size_t>(height)};
        CudaApi::check(api.memcpy2D(&copy), "memcpy2D");
        // the copy between the device memory is asynchronous, but Vulkan rewrites the buffer after this
        CudaApi::check(api.ctxSynchronize(), "ctxSynchronize");
    }

    void NvencVideoEncoder::encode(const AVFrame *frame) {
        check(avcodec_send_frame(codec.get(), frame), "avcodec_send_frame");
        int result;
        while ((result = avcodec_receive_packet(codec.get(), packet.get())) >= 0) {
            packet->stream_index = stream->index;
            if (packet->duration == 0)
                packet->duration = 1;
            av_packet_rescale_ts(packet.get(), codec->time_base, stream->time_base);
            check(av_interleaved_write_frame(format.get(), packet.get()), "av_interleaved_write_frame");
        }
        if (result != AVERROR(EAGAIN) && result != AVERROR_EOF)
            check(result, "avcodec_receive_packet");
    }

    int NvencVideoEncoder::check(const int result, const char *name) {
        if (result < 0) {
            std::array<char, AV_ERROR_MAX_STRING_SIZE> message{};
            av_strerror(result, message.data(), message.size());
            throw vkh::exception_invalid_state(std::format("{} : {}", name, message.data()));
        }
        return result;
    }
} // namespace merutilm::rff2
