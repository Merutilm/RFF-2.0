//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <array>

#include "../../Presets.hpp"

namespace merutilm::rff2 {
    /** The colors of the fire, the space and the gems. */
    struct ShdCosmosPalettePresets final : Presets::ShaderPresets::PalettePreset {
        enum class Type : uint32_t {
            LAVA, INFERNO, PLASMA, NEBULA, GALAXY, SUPERNOVA, AMETHYST, EMERALD, OPAL, OBSIDIAN_GOLD
        };

        static constexpr const char *THEME = "Cosmos & Minerals";

        // the order is the same as Type
        static constexpr std::array NAMES = {
            "Lava", "Inferno", "Plasma", "Nebula", "Galaxy", "Supernova", "Amethyst", "Emerald", "Opal",
            "Obsidian Gold"
        };

        Type type;

        explicit ShdCosmosPalettePresets(Type type);

        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };
} // namespace merutilm::rff2
