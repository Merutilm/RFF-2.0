//
// Created by Merutilm on 9/6/26.
//

#pragma once
#include <type_traits>
#include <vulkan-helper/engine/context/BufferContext.hpp>
#include <vulkan-helper/engine/context/WindowContext.hpp>
#include "../util/Utilities.h"
#include "vulkan-helper/engine/executor/ScopedNewCommandBufferExecutor.hpp"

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
        bool dirty = false;
        std::vector<std::byte> dirtyBitmap;
        std::vector<VkBufferCopy> regions;
        vkh::BufferContext ctx{};
        vkh::BufferContext localCtx{};
        uint64_t allowedMaximumSize = INITIAL_MAXIMUM_MEMORY;

        MemoryAllocationMode mode = MemoryAllocationMode::NONE;

        static constexpr uint64_t UPLOAD_CHUNK_SIZE = 256;
        std::byte *raw = nullptr;
        size_t sizeUsed = 0;
        size_t allocated = 0;

        explicit CachedPodVector(vkh::WindowContext &wc) : wc(wc) {}

        ~CachedPodVector() {
            if (mode == MemoryAllocationMode::NATIVE) {
                free(raw);
            }
            if (mode == MemoryAllocationMode::VK_BUFFER) {
                vkh::BufferContext::unmapMemory(wc.core, ctx);
                vkh::BufferContext::destroyContext(wc.core, ctx);
                vkh::BufferContext::destroyContext(wc.core, localCtx);
            }
        }
        CachedPodVector(const CachedPodVector &) = delete;
        CachedPodVector operator=(const CachedPodVector &) = delete;
        CachedPodVector(CachedPodVector &&) = delete;
        CachedPodVector operator=(const CachedPodVector &&) = delete;

        template<typename Pod>
            requires std::is_trivially_copyable_v<Pod>
        void resizeWithWarning(const size_t newSize, const bool makeGpuReadable) {

            const size_t allocationSize = newSize * sizeof(Pod);
            if (allocationSize > allocated || allocationSize < allocated / 4 + 1 ||
                makeGpuReadable != (mode == MemoryAllocationMode::VK_BUFFER)) {

                if (allowedMaximumSize < allocationSize &&
                    !vkh::logger::messagebox_yn(
                            "Warning", "The application has requested more than {} of memory. Do you want to continue?",
                            Utilities::formatByte(allocationSize))) {
                    throw allocation_cancelled();
                }

                allowedMaximumSize = std::max(allowedMaximumSize, allocationSize);
                if (mode == MemoryAllocationMode::NATIVE) {
                    free(raw);
                }
                if (mode == MemoryAllocationMode::VK_BUFFER) {
                    vkh::BufferContext::unmapMemory(wc.core, ctx);
                    vkh::BufferContext::destroyContext(wc.core, ctx);
                    vkh::BufferContext::destroyContext(wc.core, localCtx);
                }

                ctx = {};
                localCtx = {};
                raw = nullptr;
                allocated = 0;
                sizeUsed = 0;
                mode = MemoryAllocationMode::NONE;

                if (newSize == 0) {
                    return;
                }

                if (makeGpuReadable) {
                    ctx = vkh::BufferContext::createContext(
                            wc.core,
                            {.size = allocationSize,
                             .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                             .properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT |
                                           VK_MEMORY_PROPERTY_HOST_CACHED_BIT});
                    localCtx = vkh::BufferContext::createContext(
                            wc.core, {.size = allocationSize,
                                      .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                                      .properties = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT});


                    if (ctx.buffer == VK_NULL_HANDLE || localCtx.buffer == VK_NULL_HANDLE) {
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
                resetDirty();
            }
#ifndef NDEBUG
            if (raw != nullptr)
                std::ranges::fill_n(raw, allocationSize, static_cast<std::byte>(0));
#endif
            sizeUsed = newSize;
        }


        void resetDirty() {
            dirty = false;
            dirtyBitmap = sizeUsed == 0 ? std::vector<std::byte>{}
                                        : std::vector<std::byte>((sizeUsed - 1) / UPLOAD_CHUNK_SIZE + 1);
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

        void markElement(const size_t index, const size_t size) {
            if (localCtx.buffer == VK_NULL_HANDLE || size == 0)
                return;
            assert(index + size <= sizeUsed);
            const size_t beginIndex = index / UPLOAD_CHUNK_SIZE;
            const size_t endIndex = (index + size - 1) / UPLOAD_CHUNK_SIZE + 1;
            std::fill(dirtyBitmap.begin() + beginIndex, dirtyBitmap.begin() + endIndex, static_cast<std::byte>(1));
            dirty = true;
        }

        void cmdUpload(const VkCommandBuffer cbh) {
            if (localCtx.buffer == VK_NULL_HANDLE || !dirty)
                return;

            bool continuous = false;
            size_t begin = 0;
            size_t end = 0;

            for (size_t i = 0; i < dirtyBitmap.size(); ++i) {
                if (dirtyBitmap[i] == static_cast<std::byte>(1)) {
                    if (!continuous) {
                        begin = i * UPLOAD_CHUNK_SIZE * elementSize;
                        continuous = true;
                    }
                } else {
                    if (continuous) {
                        end = i * UPLOAD_CHUNK_SIZE * elementSize;
                        continuous = false;
                        regions.push_back(VkBufferCopy{.srcOffset = begin, .dstOffset = begin, .size = end - begin});
                    }
                }
            }

            if (continuous) {
                regions.push_back(
                        VkBufferCopy{.srcOffset = begin, .dstOffset = begin, .size = sizeUsed * elementSize - begin});
            }

            assert(regions.size() > 0);
            vkCmdCopyBuffer(cbh, ctx.buffer, localCtx.buffer, static_cast<uint32_t>(regions.size()), regions.data());
        }
    };
} // namespace merutilm::rff2
