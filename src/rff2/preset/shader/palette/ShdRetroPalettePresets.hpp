//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <array>

#include "../../Presets.hpp"

namespace merutilm::rff2 {
    /** The colors of the metals, the monochrome and the old media. */
    struct ShdRetroPalettePresets final : Presets::ShaderPresets::PalettePreset {
        enum class Type : uint32_t {
            GOLD, SILVER, COPPER, SEPIA, MONOCHROME, INK, BLUEPRINT, CYBERPUNK, SYNTHWAVE, VINTAGE_FILM
        };

        static constexpr const char *THEME = "Metal & Retro";

        // the order is the same as Type
        static constexpr std::array NAMES = {
            "Gold", "Silver", "Copper", "Sepia", "Monochrome", "Ink", "Blueprint", "Cyberpunk", "Synthwave",
            "Vintage Film"
        };

        Type type;

        explicit ShdRetroPalettePresets(Type type);

        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };
} // namespace merutilm::rff2
