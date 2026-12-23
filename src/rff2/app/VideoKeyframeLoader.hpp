//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <future>

#include "VideoKeyframe.hpp"

namespace merutilm::rff2 {
    /**
     * Creates the next keyframe in the background while the current one is rendered. <br/>
     * The settings must outlive this object, and the destructor waits until the background thread is finished.
     */
    class VideoKeyframeLoader final {
        const std::filesystem::path directory;
        const Settings &settings;
        std::shared_ptr<VideoKeyframe> current = nullptr;
        std::future<std::shared_ptr<VideoKeyframe>> next;
        uint32_t nextID = 0;

    public:
        explicit VideoKeyframeLoader(std::filesystem::path directory, const Settings &settings) :
            directory(std::move(directory)), settings(settings) {}

        /** Waits for the prepared keyframe, or creates it now if it is not prepared. */
        [[nodiscard]] std::shared_ptr<VideoKeyframe> get(const uint32_t id) {
            if (!next.valid() || nextID != id)
                prepare(id);
            current = next.get();
            return current;
        }

        /** Only the members which are not changed by releaseModular() are read from the current keyframe. */
        void prepare(const uint32_t id) {
            nextID = id;
            next = std::async(std::launch::async, [this, id, previous = current] {
                return std::make_shared<VideoKeyframe>(
                        VideoKeyframe::create(directory, id, settings, previous.get()));
            });
        }
    };
} // namespace merutilm::rff2
