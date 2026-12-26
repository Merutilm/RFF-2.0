//
// Created by Merutilm on 2025-05-28.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <array>

#include "../../Presets.hpp"

namespace merutilm::rff2 {
    struct ShdBloomPresets final : Presets::ShaderPresets::BloomPreset {
        enum class Type : uint32_t {
            DISABLED, HIGHLIGHTED, HIGHLIGHTED_STRONG, WEAK, NORMAL, STRONG, NEON, SOFT_GLOW, PASTEL_GLOW, SPARKLE,
            OVERDRIVE
        };

        // the order is the same as Type
        static constexpr std::array NAMES = {
            "Disabled", "Highlighted", "Highlighted Strong", "Weak", "Normal", "Strong", "Neon", "Soft Glow",
            "Pastel Glow", "Sparkle", "Overdrive"
        };

        Type type;

        explicit ShdBloomPresets(Type type);

        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdBloomSettings genBloom() const override;
    };
} // namespace merutilm::rff2
