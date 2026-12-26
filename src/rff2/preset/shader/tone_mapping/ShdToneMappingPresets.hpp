//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <array>

#include "../../Presets.hpp"

namespace merutilm::rff2 {
    struct ShdToneMappingPresets final : Presets::ShaderPresets::ToneMappingPreset {
        enum class Type : uint32_t {
            DISABLED, SOFT, MEDIUM, STRONG
        };

        // the order is the same as Type
        static constexpr std::array NAMES = {
            "Disabled", "Soft", "Medium", "Strong"
        };

        Type type;

        explicit ShdToneMappingPresets(Type type);

        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdToneMappingSettings genToneMapping() const override;
    };
} // namespace merutilm::rff2
