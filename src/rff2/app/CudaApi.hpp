//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <cstddef>
#include <cstdint>

// The types used by the header of FFmpeg, which includes <cuda.h> if CUDA_VERSION is not defined.
#define CUDA_VERSION 12000
using CUcontext = struct CUctx_st *;
using CUstream = struct CUstream_st *;
#include <libavutil/hwcontext_cuda.h>

namespace merutilm::rff2 {
    /**
     * The functions of CUDA to read the memory of Vulkan. The names and layouts are the same as cuda.h. <br/>
     * The library is loaded at runtime, so CUDA is not required to build or start the program.
     */
    class CudaApi final {
    public:
        using Result = int; // 0 is success
        using Device = int;
        using DevicePtr = unsigned long long;
        using ExternalMemory = struct CUextMemory_st *;

        static constexpr int EXTERNAL_MEMORY_OPAQUE_FD = 1;
        static constexpr int EXTERNAL_MEMORY_OPAQUE_WIN32 = 2;
        static constexpr unsigned EXTERNAL_MEMORY_DEDICATED = 1;
        static constexpr int MEMORY_TYPE_DEVICE = 2;
        static constexpr size_t UUID_SIZE = 16;

        // CUDA_EXTERNAL_MEMORY_HANDLE_DESC
        struct ExternalMemoryDesc {
            int type;
            union {
                int fd;
                struct {
                    void *handle;
                    const void *name;
                } win32;
                const void *nvSciBufObject;
            } handle;
            unsigned long long size;
            unsigned flags;
            unsigned reserved[16];
        };

        // CUDA_EXTERNAL_MEMORY_BUFFER_DESC
        struct ExternalMemoryBufferDesc {
            unsigned long long offset;
            unsigned long long size;
            unsigned flags;
            unsigned reserved[16];
        };

        // CUDA_MEMCPY2D
        struct Memcpy2D {
            size_t srcXInBytes;
            size_t srcY;
            int srcMemoryType;
            const void *srcHost;
            DevicePtr srcDevice;
            void *srcArray;
            size_t srcPitch;
            size_t dstXInBytes;
            size_t dstY;
            int dstMemoryType;
            void *dstHost;
            DevicePtr dstDevice;
            void *dstArray;
            size_t dstPitch;
            size_t WidthInBytes;
            size_t Height;
        };

#ifdef _WIN32
#define RFF_CUDA_API __stdcall
#else
#define RFF_CUDA_API
#endif
        Result(RFF_CUDA_API *init)(unsigned flags) = nullptr;
        Result(RFF_CUDA_API *deviceGetCount)(int *count) = nullptr;
        Result(RFF_CUDA_API *deviceGet)(Device *device, int ordinal) = nullptr;
        Result(RFF_CUDA_API *deviceGetUuid)(void *uuid, Device device) = nullptr;
        Result(RFF_CUDA_API *ctxPushCurrent)(CUcontext context) = nullptr;
        Result(RFF_CUDA_API *ctxPopCurrent)(CUcontext *context) = nullptr;
        Result(RFF_CUDA_API *ctxSynchronize)() = nullptr;
        Result(RFF_CUDA_API *importExternalMemory)(ExternalMemory *memory, const ExternalMemoryDesc *desc) = nullptr;
        Result(RFF_CUDA_API *destroyExternalMemory)(ExternalMemory memory) = nullptr;
        Result(RFF_CUDA_API *externalMemoryGetMappedBuffer)(DevicePtr *ptr, ExternalMemory memory,
                                                            const ExternalMemoryBufferDesc *desc) = nullptr;
        Result(RFF_CUDA_API *memFree)(DevicePtr ptr) = nullptr;
        Result(RFF_CUDA_API *memcpy2D)(const Memcpy2D *copy) = nullptr;
#undef RFF_CUDA_API

        /** Loads the library. @throw vkh::exception_init if one of the functions does not exist */
        explicit CudaApi();

        /** The library is not unloaded, because FFmpeg and the driver share it. */
        ~CudaApi() = default;

        CudaApi(const CudaApi &) = delete;

        CudaApi &operator=(const CudaApi &) = delete;

        CudaApi(CudaApi &&) = delete;

        CudaApi &operator=(CudaApi &&) = delete;

        /** @throw vkh::exception_init if the result is not success */
        static void check(Result result, const char *name);

        /** @return ordinal of the device which has the UUID. @throw vkh::exception_init if it does not exist */
        [[nodiscard]] int findDevice(const uint8_t *uuid) const;
    };
} // namespace merutilm::rff2
