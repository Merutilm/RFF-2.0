//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <array>

#include "../../Presets.hpp"

namespace merutilm::rff2 {
    struct ShdLightRaysPresets final : Presets::ShaderPresets::LightRaysPreset {
        enum class Type : uint32_t {
            DISABLED, SUBTLE, SUNBEAM, LONG_RAYS, BURST
        };

        // the order is the same as Type
        static constexpr std::array NAMES = {
            "Disabled", "Subtle", "Sunbeam", "Long Rays", "Burst"
        };

        Type type;

        explicit ShdLightRaysPresets(Type type);

        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdLightRaysSettings genLightRays() const override;
    };
} // namespace merutilm::rff2
