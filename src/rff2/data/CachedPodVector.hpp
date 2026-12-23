//
// Created by Merutilm on 9/6/26.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <type_traits>
#include <vulkan-helper/engine/context/BufferContext.hpp>
#include <vulkan-helper/engine/context/WindowContext.hpp>
#include "../util/Utilities.h"
#include "vulkan-helper/util/BufferImageContextUtils.hpp"

namespace merutilm::rff2 {

    enum class MemoryAllocationMode { NONE, NATIVE, VK_BUFFER };

    struct allocation_failed : std::runtime_error {
        explicit allocation_failed() : std::runtime_error("allocation failed") {}
    };
    struct allocation_cancelled : std::runtime_error {
        explicit allocation_cancelled() : std::runtime_error("allocation cancelled") {}
    };


    struct CachedPodVector {

        size_t elementSize = 0;

        static constexpr uint64_t INITIAL_MAXIMUM_MEMORY = 17179869184;
        vkh::WindowContext &wc;
        vkh::BufferContext ctx{};
        uint64_t allowedMaximumSize = INITIAL_MAXIMUM_MEMORY;

        MemoryAllocationMode mode = MemoryAllocationMode::NONE;

        std::byte *raw = nullptr;
        size_t sizeUsed = 0;
        size_t allocated = 0;

        explicit CachedPodVector(vkh::WindowContext &wc) : wc(wc) {}

        ~CachedPodVector() { release(); }
        CachedPodVector(const CachedPodVector &) = delete;
        CachedPodVector operator=(const CachedPodVector &) = delete;
        CachedPodVector(CachedPodVector &&) = delete;
        CachedPodVector operator=(const CachedPodVector &&) = delete;

        template<typename Pod>
            requires std::is_trivially_copyable_v<Pod>
        void resizeWithWarning(const size_t newSize, const bool makeGpuReadable) {

            const size_t allocationSize = newSize * sizeof(Pod);
            if (ctx.localized || allocationSize > allocated || allocationSize < allocated / 4 + 1 ||
                makeGpuReadable != (mode == MemoryAllocationMode::VK_BUFFER)) {

                if (allowedMaximumSize < allocationSize &&
                    !vkh::logger::messagebox_yn(
                            "Warning", "The application has requested more than {} of memory. Do you want to continue?",
                            Utilities::formatByte(allocationSize))) {
                    throw allocation_cancelled();
                }

                allowedMaximumSize = std::max(allowedMaximumSize, allocationSize);
                release();

                if (newSize == 0) {
                    return;
                }

                if (makeGpuReadable) {
                    ctx = vkh::BufferContext::createContext(
                            wc.core,
                            {.size = allocationSize,
                             .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                             .properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT |
                                           VK_MEMORY_PROPERTY_HOST_CACHED_BIT,
                             .localization = vkh::BufferLocalization::UNIDIRECTIONAL});
                    if (ctx.buffer == VK_NULL_HANDLE) {
                        vkh::logger::log("Memory allocation failed!!");
                        throw allocation_failed();
                    }

                    vkh::BufferContext::mapMemory(wc.core, ctx);

                    if (ctx.mappedMemory == nullptr) {
                        vkh::logger::log("Memory mapping failed!!");
                        vkh::BufferContext::destroyContext(wc.core, ctx);
                        ctx = {};
                        throw allocation_failed();
                    }

                    raw = ctx.mappedMemory;
                    mode = MemoryAllocationMode::VK_BUFFER;
                } else {

                    raw = static_cast<std::byte *>(malloc(allocationSize));

                    if (!raw) {
                        vkh::logger::log("Memory allocation failed!!");
                        throw allocation_failed();
                    }

                    mode = MemoryAllocationMode::NATIVE;
                }
                allocated = allocationSize;
                elementSize = sizeof(Pod);
            }
#ifndef NDEBUG
            if (raw != nullptr)
                std::ranges::fill_n(raw, allocationSize, static_cast<std::byte>(0));
#endif
            sizeUsed = newSize;
        }


        template<typename Pod>
            requires std::is_trivially_copyable_v<Pod>
        Pod &interpret(const size_t offset) {
            assert(sizeof(Pod) == elementSize);
            return *(reinterpret_cast<Pod *>(raw) + offset);
        }

        template<typename Pod>
            requires std::is_trivially_copyable_v<Pod>
        std::span<Pod> interpret(const size_t offset, size_t len) {
            assert(sizeof(Pod) == elementSize);
            return std::span(reinterpret_cast<Pod *>(raw) + offset, len);
        }

        /** Moves the data to the device-local memory. The data must be completely generated before calling this. */
        void localize(vkh::CommandPool &commandPool) {
            if (ctx.localized || mode != MemoryAllocationMode::VK_BUFFER)
                return;

            vkh::BufferImageContextUtils::localize(commandPool, ctx);
            raw = nullptr;
        }

    private:
        void release() {
            if (mode == MemoryAllocationMode::NATIVE) {
                free(raw);
            }
            if (mode == MemoryAllocationMode::VK_BUFFER) {
                if (!ctx.localized)
                    vkh::BufferContext::unmapMemory(wc.core, ctx);
                vkh::BufferContext::destroyContext(wc.core, ctx);
            }

            ctx = {};
            raw = nullptr;
            allocated = 0;
            sizeUsed = 0;
            mode = MemoryAllocationMode::NONE;
        }
    };
} // namespace merutilm::rff2
