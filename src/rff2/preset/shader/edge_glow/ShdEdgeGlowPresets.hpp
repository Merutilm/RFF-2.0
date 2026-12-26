//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <array>

#include "../../Presets.hpp"

namespace merutilm::rff2 {
    struct ShdEdgeGlowPresets final : Presets::ShaderPresets::EdgeGlowPreset {
        enum class Type : uint32_t {
            DISABLED, NEON, SOFT, EMBER, ICE
        };

        // the order is the same as Type
        static constexpr std::array NAMES = {
            "Disabled", "Neon", "Soft", "Ember", "Ice"
        };

        Type type;

        explicit ShdEdgeGlowPresets(Type type);

        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdEdgeGlowSettings genEdgeGlow() const override;
    };
} // namespace merutilm::rff2
