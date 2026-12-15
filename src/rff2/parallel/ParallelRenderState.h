//
// Created by Merutilm on 2025-05-09.
//

#pragma once
#include <functional>
#include <future>
#include <mutex>
#include <thread>

#include "vulkan-helper/base/logger.hpp"

namespace merutilm::rff2 {
    class ParallelRenderState final {
        std::mutex mutex;
        std::jthread thread = std::jthread([](const std::stop_token&) {
            //default empty thread
        });


    public:
        ParallelRenderState() = default;

        template<typename T> requires std::is_invocable_r_v<void, T>
        void createThread(T &&func) {
            std::scoped_lock lock(mutex);

            cancelUnsafe();
            std::promise<void> promise;
            std::shared_future<void> ready = promise.get_future().share();
            thread = std::jthread([ready, f = std::forward<T>(func)]() mutable {
                ready.wait();
                f();
            });
            promise.set_value();
        }

        [[nodiscard]] std::stop_token stopToken() const;

        [[nodiscard]] bool interruptRequested() const;

        void cancel();

        void interrupt();

    private:
        void cancelUnsafe();
    };


}