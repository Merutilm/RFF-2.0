//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <array>

#include "../../Presets.hpp"

namespace merutilm::rff2 {
    /**
     * The palettes which existed before the themes.
     *
     * LONG_STRATA has the colors of the other presets from the period of 1.8e7 to 1e35, and the highest level is repeated
     * with the longer periods. It is for the maps which have both of very large and very small differences of the
     * iterations.
     */
    struct ShdLegacyPalettePresets final : Presets::ShaderPresets::PalettePreset {
        enum class Type : uint32_t {
            CLASSIC_1, CLASSIC_2, CINEMATIC, DESERT, LONG_RANDOM_64, LONG_RAINBOW_7, RAINBOW, AURORA, MARBLE, NEON,
            NEON_RAINBOW, SEDIMENT, RECURSIVE_EMBER, RECURSIVE_SPECTRUM, LONG_STRATA
        };

        static constexpr const char *THEME = "Legacy";

        // the order is the same as Type
        static constexpr std::array NAMES = {
            "Classic 1", "Classic 2", "Cinematic", "Desert", "Long Random 64", "Long Rainbow 7", "Rainbow", "Aurora",
            "Marble", "Neon", "Neon Rainbow", "Sediment", "Recursive Ember", "Recursive Spectrum", "Long Strata"
        };

        Type type;

        explicit ShdLegacyPalettePresets(Type type);

        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] bool isIntervalFixed() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };
} // namespace merutilm::rff2
