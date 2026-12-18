//
// Created by Merutilm on 2025-05-09.
//

#pragma once
#include <vector>
#include "ParallelRenderState.h"
#include "SIMDChunk.hpp"
namespace merutilm::rff2 {
    using ParallelArrayRenderer = std::function<void(SIMDChunk &)>;

    template<typename Func> requires std::is_invocable_r_v<void, Func, SIMDChunk &>
    class ParallelDispatcher {
        ParallelRenderState &state;
        uint32_t threads;
        uint16_t xRes;
        uint16_t yRes;
        uint32_t blockSize;
        Func func;

    public:
        ParallelDispatcher(ParallelRenderState &state, uint16_t xRes, uint16_t yRes,
                                uint32_t threads, uint32_t blockSize, Func &&func);

        void dispatch() const;

    private:
        void process(glm::uvec2 startPoint, size_t threadId) const;
    };

    // DEFINITION OF PARALLEL ARRAY DISPATCHER


    template<typename Func> requires std::is_invocable_r_v<void, Func, SIMDChunk &>
    ParallelDispatcher<Func>::ParallelDispatcher(ParallelRenderState &state,
                                                        const uint16_t xRes, const uint16_t yRes,
                                                        const uint32_t threads,
                                                        const uint32_t blockSize,
                                                        Func &&func) :
        state(state), threads(threads), xRes(xRes), yRes(yRes), blockSize(blockSize), func(std::move(func)) {}

    template<typename Func> requires std::is_invocable_r_v<void, Func, SIMDChunk &>
    void ParallelDispatcher<Func>::dispatch() const {
        if (state.interruptRequested()) {
            return;
        }

        std::vector<std::jthread> threadPool;
        threadPool.reserve(threads);

        std::vector<glm::uvec2> chunkStartPoints;
        std::atomic<uint32_t> counter;

        for (uint32_t i = 0; i * blockSize < xRes; ++i) {
            for (uint32_t j = 0; j * blockSize < yRes; ++j) {
                chunkStartPoints.emplace_back(i * blockSize, j * blockSize);
            }
        }
        // std::ranges::shuffle(chunkStartPoints, rff_random::gen);


        for (uint32_t i = 0; i < threads; ++i) {
            threadPool.emplace_back([this, i, &counter, &chunkStartPoints] {
                for (uint32_t c = counter++; c < chunkStartPoints.size(); c = counter++) {
                    if (state.interruptRequested()) return;
                    const glm::uvec2 startPoint = chunkStartPoints[c];
                    process(startPoint, i);
                }
            });
        }

        for (auto &t: threadPool) {
            if (t.joinable()) {
                t.join();
            }
        }
    }


    template<typename Func> requires std::is_invocable_r_v<void, Func, SIMDChunk &>
    void ParallelDispatcher<Func>::process(const glm::uvec2 startPoint, const size_t threadId) const {

        SIMDChunk chunk = {
            .threadId = threadId,
            .validLen = 0,
            .xRes = xRes,
            .yRes = yRes,
        }; //null pointer protection


        uint32_t filled = 0;

        for (uint32_t i = 0; i < blockSize; ++i) {

            auto x = startPoint.x + i;
            if (x >= xRes) break;

            for (uint32_t j = 0; j < blockSize; ++j) {
                auto y = startPoint.y + j;
                if (y >= yRes) break;

                SIMDChunkInfo chunkData{
                    .x = x,
                    .y = y
                };

                chunk.data[filled] = std::move(chunkData);
                chunk.validLen = ++filled;
                filled %= RFF_SIMD_CHUNK_SIZE;
                if (filled == 0) {
                    func(chunk);
                    chunk.validLen = 0;
                }
            }
        }

        if (chunk.validLen != 0) func(chunk);
    }


} // namespace merutilm::rff2
