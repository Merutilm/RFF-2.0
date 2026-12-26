//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once

#include <functional>
#include <unordered_map>

#include "../../constants/UIConstants.hpp"
#include "Ease.hpp"

namespace merutilm::rff2 {
    /** Runs all animations of the panel. */
    class PanelAnimationManager {
        struct Animation {
            std::function<void(float)> step;
            float seconds;
            float elapsed;
        };

        std::unordered_map<const void *, Animation> animations;

    public:
        /**
         * Starts the animation. The previous animation of the same target is replaced.
         * @param target the address of the value to animate, only used to distinguish the animations
         * @param action called every frame with t, it is always 1 at the last frame
         * @param ease one of Ease
         */
        template<typename Action, typename EaseFunction>
        void animate(const void *target, Action action, EaseFunction ease,
                     const float seconds = Constants::UI::ANIMATION_SECONDS) {
            animations.insert_or_assign(target, Animation{
                                                        .step = [action, ease](const float e) { action(ease(e)); },
                                                        .seconds = seconds,
                                                        .elapsed = 0,
                                                });
        }

        /** Moves the value from the current one to the end. */
        template<typename EaseFunction>
        void animateTo(float &value, const float end, EaseFunction ease,
                       const float seconds = Constants::UI::ANIMATION_SECONDS) {
            animate(
                    &value, [&value, begin = value, end](const float t) { value = begin + (end - begin) * t; }, ease,
                    seconds);
        }

        void stop(const void *target) { animations.erase(target); }

        /** It is still true at the last frame. */
        [[nodiscard]] bool isRunning(const void *target) const { return animations.contains(target); }

        /** Must be called once per frame, before drawing. */
        void update(float dt);
    };
} // namespace merutilm::rff2
