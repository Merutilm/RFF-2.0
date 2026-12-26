//
// Created by Merutilm on 2025-05-28.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <array>

#include "../../Presets.hpp"

namespace merutilm::rff2 {
    struct ShdColorPresets final : Presets::ShaderPresets::ColorPreset {
        enum class Type : uint32_t {
            DISABLED, WEAK_CONTRAST, HIGH_CONTRAST, DULL, VIVID, WARM_FILM, FADED, PUNCHY, MONOCHROME, NIGHT
        };

        // the order is the same as Type
        static constexpr std::array NAMES = {
            "Disabled", "Weak Contrast", "High Contrast", "Dull", "Vivid", "Warm Film", "Faded", "Punchy",
            "Monochrome", "Night"
        };

        Type type;

        explicit ShdColorPresets(Type type);

        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdColorSettings genColor() const override;
    };
} // namespace merutilm::rff2
