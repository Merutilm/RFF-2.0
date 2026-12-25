//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <algorithm>
#include <cstdint>
#include <thread>
#include <vector>

#include "ParallelDispatcher.h"

namespace merutilm::rff2 {
    /** ParallelDispatcher for one-dimensional arrays, whose length can be larger than the limit of the image. */
    struct ParallelRange {
        ParallelRange() = delete;

        /** @param func called with the beginning (inclusive) and the end (exclusive) of each part of the array */
        template<typename Func>
            requires std::is_invocable_r_v<void, Func, size_t, size_t>
        static void dispatch(const size_t len, Func &&func,
                             const uint32_t threads = std::max(1u, std::thread::hardware_concurrency())) {
            constexpr size_t MAX_PARTS = 1024;
            const size_t parts = std::min(len, MAX_PARTS);
            if (parts == 0)
                return;
            auto process = [&func, len, parts](const SIMDChunk &chunk) {
                for (uint32_t i = 0; i < chunk.validLen; ++i) {
                    const size_t part = chunk.data[i].x;
                    func(len * part / parts, len * (part + 1) / parts);
                }
            };
            // it must not be interrupted by the fractal calculation, so uses its own state
            ParallelRenderState state;
            ParallelDispatcher(state, static_cast<uint16_t>(parts), 1, threads, 1, std::move(process))
                    .dispatch();
        }

        /**
         * Creates the array filled with zero. The OS assigns the memory when each page is written for the first time,
         * and it takes most of the time if the array is large. So the pages are written in parallel first.
         */
        template<typename T>
            requires std::is_trivially_copyable_v<T>
        [[nodiscard]] static std::vector<T> createArray(const size_t len) {
            constexpr size_t PAGE_SIZE = 4096;
            std::vector<T> result;
            result.reserve(len);
            auto *memory = reinterpret_cast<volatile std::byte *>(result.data());
            dispatch(len * sizeof(T) / PAGE_SIZE, [memory](const size_t begin, const size_t end) {
                for (size_t i = begin; i < end; ++i) {
                    memory[i * PAGE_SIZE] = std::byte{0};
                }
            });
            result.resize(len);
            return result;
        }
    };
} // namespace merutilm::rff2
