//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#include "PanelAnimationManager.hpp"

#include <algorithm>
#include <ranges>
#include <vector>

namespace merutilm::rff2 {
    void PanelAnimationManager::update(const float dt) {
        std::erase_if(animations, [](const auto &entry) { return entry.second.elapsed >= entry.second.seconds; });

        // the action can start or stop the other animations
        std::vector<const void *> targets;
        targets.reserve(animations.size());
        for (const auto &target: animations | std::views::keys) {
            targets.push_back(target);
        }

        for (const void *target: targets) {
            if (const auto found = animations.find(target); found != animations.end()) {
                Animation &animation = found->second;
                animation.elapsed = std::min(animation.elapsed + dt, animation.seconds);

                const auto step = animation.step;
                step(animation.seconds > 0 ? animation.elapsed / animation.seconds : 1);
            }
        }
    }
} // namespace merutilm::rff2
