//
// Created by Merutilm on 12/17/26.
//

#pragma once

#include "../calc/iteration_types.hpp"
#include "../data/GraphicsMatrixBuffer.h"
#include "HNREPeriodMat.hpp"
#include "IterationView.hpp"

namespace merutilm::rff2 {
    struct PixelIterationBuffer {
        vkh::Core &core;
        HNREPeriodMat periodMat;
        uint32_t width = 0;
        uint32_t height = 0;
        std::vector<itt::ptb> iterationBuf;

        std::unique_ptr<GraphicsMatrixBuffer<double>> visibleLogIterationBuf; // TODO to vector, migration in progress
        std::vector<double> visibleDecIterationBuf;
        std::unique_ptr<GraphicsMatrixBuffer<double>> paletteIterationBuf;
        std::unique_ptr<GraphicsMatrixBuffer<double>> stripe1IterationBuf;
        std::unique_ptr<GraphicsMatrixBuffer<double>> stripe2IterationBuf;
        std::unique_ptr<GraphicsMatrixBuffer<double>> slopeIterationBuf;


        explicit PixelIterationBuffer(vkh::Core &core) : core(core) {}

        void reloadIterationBuf(HNREPeriodMat newPeriodMat) {
            if (periodMat.levels() == newPeriodMat.levels()) {
                periodMat = std::move(newPeriodMat);
                return;
            }
            const size_t len = width * height * (newPeriodMat.levels() + 1);
            auto iterationBuf1 = std::vector<itt::ptb>(len);
            iterationBuf = std::move(iterationBuf1);
            periodMat = std::move(newPeriodMat);
        }

        void resize(const uint32_t newWidth, const uint32_t newHeight) {
            if (width == newWidth && height == newHeight) {
                return;
            }

            core.getLogicalDevice().waitDeviceIdle();
            try {
                paletteIterationBuf = std::make_unique<GraphicsMatrixBuffer<double>>(
                        core, newWidth, newHeight, VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT |
                                VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
                stripe1IterationBuf = std::make_unique<GraphicsMatrixBuffer<double>>(
                        core, newWidth, newHeight, VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT |
                                VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
                stripe2IterationBuf = std::make_unique<GraphicsMatrixBuffer<double>>(
                        core, newWidth, newHeight, VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT |
                                VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
                slopeIterationBuf = std::make_unique<GraphicsMatrixBuffer<double>>(
                        core, newWidth, newHeight, VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT |
                                VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
                visibleLogIterationBuf = std::make_unique<GraphicsMatrixBuffer<double>>(
                        core, newWidth, newHeight, VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT |
                                VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
                visibleDecIterationBuf = std::vector<double>(newWidth * newHeight);


                width = newWidth;
                height = newHeight;
            } catch (...) {
                paletteIterationBuf = nullptr;
                stripe1IterationBuf = nullptr;
                stripe2IterationBuf = nullptr;
                slopeIterationBuf = nullptr;
                width = 0;
                height = 0;
                throw;
            }
        }

        void fillDefault() {
            if (!paletteIterationBuf)
                return;
            paletteIterationBuf->fillDefault();
            stripe1IterationBuf->fillDefault();
            stripe2IterationBuf->fillDefault();
            slopeIterationBuf->fillDefault();
            visibleLogIterationBuf->fillDefault();
            std::ranges::fill(visibleDecIterationBuf, 0);
            std::ranges::fill(iterationBuf, 0);
        }

        IterationView makeIterationView(const uint32_t x, const uint32_t y) {
            assert(x < width && y < height);
            const size_t index = y * width + x;
            const size_t levels = periodMat.levels() + 1;
            return {.iterationsArray = std::span(iterationBuf.begin() + index * levels, levels),
                    .logIteration = &(*visibleLogIterationBuf)[index],
                    .decIteration = &visibleDecIterationBuf[index],
                    .paletteMod = &(*paletteIterationBuf)[index],
                    .stripe1Mod = &(*stripe1IterationBuf)[index],
                    .stripe2Mod = &(*stripe2IterationBuf)[index],
                    .slopeMod = &(*slopeIterationBuf)[index]};
        }
    };
} // namespace merutilm::rff2
