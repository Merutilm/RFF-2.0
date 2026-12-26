//
// Created by Merutilm on 2025-05-28.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <array>

#include "../../Presets.hpp"

namespace merutilm::rff2 {
    struct ShdSurfacePresets final : Presets::ShaderPresets::SurfacePreset {
        enum class Type : uint32_t {
            DISABLED, HIGH_CONTRAST, REFLECTIVE, TRANSLUCENT, REVERSED, MICRO, NANO, GLOSSY, SOFT_CLAY, DEEP_RELIEF,
            WATER, GLASS, SOAP_BUBBLE, MOTHER_OF_PEARL, CHROME, BRUSHED_METAL, CERAMIC
        };

        // the order is the same as Type
        static constexpr std::array NAMES = {
            "Disabled", "High Contrast", "Reflective", "Translucent", "Reversed", "Micro", "Nano", "Glossy",
            "Soft Clay", "Deep Relief", "Water", "Glass", "Soap Bubble", "Mother of Pearl", "Chrome", "Brushed Metal",
            "Ceramic"
        };

        Type type;

        explicit ShdSurfacePresets(Type type);

        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdSurfaceSettings genSurface() const override;
    };
} // namespace merutilm::rff2
