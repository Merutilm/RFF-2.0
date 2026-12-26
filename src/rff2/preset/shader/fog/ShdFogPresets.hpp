//
// Created by Merutilm on 2025-05-28.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <array>

#include "../../Presets.hpp"

namespace merutilm::rff2 {
    struct ShdFogPresets final : Presets::ShaderPresets::FogPreset {
        enum class Type : uint32_t {
            DISABLED, LOW, MEDIUM, HIGH, ULTRA, HAZE, DREAMY, WIDE_SOFT, THIN_MIST, DENSE
        };

        // the order is the same as Type
        static constexpr std::array NAMES = {
            "Disabled", "Low", "Medium", "High", "Ultra", "Haze", "Dreamy", "Wide Soft", "Thin Mist", "Dense"
        };

        Type type;

        explicit ShdFogPresets(Type type);

        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdFogSettings genFog() const override;
    };
} // namespace merutilm::rff2
