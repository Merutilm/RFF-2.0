//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#include "CudaApi.hpp"

#include <array>
#include <cstring>
#include <format>

#include "vulkan-helper/base/exception.hpp"

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace merutilm::rff2 {
    CudaApi::CudaApi() {
#ifdef _WIN32
        const HMODULE library = LoadLibraryW(L"nvcuda.dll");
        const auto find = [&library](const char *name) { return GetProcAddress(library, name); };
#else
        void *library = dlopen("libcuda.so.1", RTLD_NOW);
        const auto find = [&library](const char *name) { return dlsym(library, name); };
#endif
        if (library == nullptr)
            throw vkh::exception_init("CUDA is not installed");

        const auto load = [&find]<typename F>(F &function, const char *name) {
            function = reinterpret_cast<F>(find(name));
            if (function == nullptr)
                throw vkh::exception_init(std::format("CUDA is too old, {} does not exist", name));
        };
        load(init, "cuInit");
        load(deviceGetCount, "cuDeviceGetCount");
        load(deviceGet, "cuDeviceGet");
        load(deviceGetUuid, "cuDeviceGetUuid");
        load(ctxPushCurrent, "cuCtxPushCurrent_v2");
        load(ctxPopCurrent, "cuCtxPopCurrent_v2");
        load(ctxSynchronize, "cuCtxSynchronize");
        load(importExternalMemory, "cuImportExternalMemory");
        load(destroyExternalMemory, "cuDestroyExternalMemory");
        load(externalMemoryGetMappedBuffer, "cuExternalMemoryGetMappedBuffer");
        load(memFree, "cuMemFree_v2");
        load(memcpy2D, "cuMemcpy2D_v2");
    }

    void CudaApi::check(const Result result, const char *name) {
        if (result != 0)
            throw vkh::exception_init(std::format("CUDA error {} : {}", result, name));
    }

    int CudaApi::findDevice(const uint8_t *uuid) const {
        check(init(0), "init");
        int count = 0;
        check(deviceGetCount(&count), "deviceGetCount");
        for (int i = 0; i < count; ++i) {
            Device device = 0;
            std::array<uint8_t, UUID_SIZE> deviceUuid{};
            check(deviceGet(&device, i), "deviceGet");
            check(deviceGetUuid(deviceUuid.data(), device), "deviceGetUuid");
            if (std::memcmp(deviceUuid.data(), uuid, UUID_SIZE) == 0)
                return i;
        }
        throw vkh::exception_init("The GPU used by Vulkan does not support CUDA");
    }
} // namespace merutilm::rff2
