//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <array>

#include "../../Presets.hpp"

namespace merutilm::rff2 {
    /** The colors of the landscapes. */
    struct ShdNaturePalettePresets final : Presets::ShaderPresets::PalettePreset {
        enum class Type : uint32_t {
            OCEAN, DEEP_SEA, FOREST, AUTUMN, CHERRY_BLOSSOM, GLACIER, SUNSET, DAWN, LAVENDER, CORAL_REEF
        };

        static constexpr const char *THEME = "Nature";

        // the order is the same as Type
        static constexpr std::array NAMES = {
            "Ocean", "Deep Sea", "Forest", "Autumn", "Cherry Blossom", "Glacier", "Sunset", "Dawn", "Lavender",
            "Coral Reef"
        };

        Type type;

        explicit ShdNaturePalettePresets(Type type);

        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };
} // namespace merutilm::rff2
