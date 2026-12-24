//
// Created by Merutilm on 2025-09-05.
// Modified by Claude Opus 5.6 on 2026-12-24.
//

#pragma once
#include <atomic>
#include <string>

#include "ComputeState.hpp"
#include "RecomputeMode.hpp"

namespace merutilm::rff2 {
    struct UpdateRequests {
        std::atomic<bool> defaultSettingsRequested = false;

        mutable std::mutex recomputeMutex; // it also protects the current render data of RFF2
        std::atomic<ComputeState> recomputeRequestedState = ComputeState::IDLE;
        std::atomic<RecomputeMode> recomputeMode = RecomputeMode::ALL;
        std::atomic<uint64_t> recomputeRequestCount = 0; // the number of requests, to find the request of the others

        std::mutex resizeMutex;
        std::atomic<bool> resizeRequested = false;
        VkExtent2D resizeRequestedExtent = {};

        std::atomic<bool> shaderRequested = false;

        std::mutex createImageMutex;
        std::atomic<bool> createImageRequested = false;
        std::string createImageRequestedFilename;

        void requestDefaultSettings() {
            defaultSettingsRequested = true;
        }


        void requestShader() {
            shaderRequested = true;
        }

        void requestResize(const VkExtent2D size) {
            std::scoped_lock lock(resizeMutex);
            resizeRequested = true;
            resizeRequestedExtent = size;
        }

        void requestRecompute(const RecomputeMode mode = RecomputeMode::ALL) {
            ++recomputeRequestCount;
            recomputeRequestedState = ComputeState::REQUESTED;
            recomputeMode = mode;
        }

        void requestCreateImage(const std::string_view filename = "") {

            std::scoped_lock lock(createImageMutex);
            createImageRequestedFilename = filename;
            createImageRequested = true;
        }
    };
}
