//
// Created by Merutilm on 2025-05-28.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <array>

#include "../../Presets.hpp"

namespace merutilm::rff2 {
    struct ShdStripePresets final : Presets::ShaderPresets::StripePreset {
        enum class Type : uint32_t {
            DISABLED, SLOW_ANIMATED, FAST_ANIMATED, SMOOTH, SMOOTH_TRANSLUCENT, TRIANGLE_WAVE, PULSE, DOUBLE_LINE,
            CONTOUR_MAP, FINE_CONTOUR
        };

        // the order is the same as Type
        static constexpr std::array NAMES = {
            "Disabled", "Slow Animated", "Fast Animated", "Smooth", "Smooth Translucent", "Triangle Wave", "Pulse",
            "Double Line", "Contour Map", "Fine Contour"
        };

        Type type;

        explicit ShdStripePresets(Type type);

        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdStripeSettings genStripe() const override;
    };
} // namespace merutilm::rff2
