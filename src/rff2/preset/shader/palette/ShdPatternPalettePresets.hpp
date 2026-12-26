//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <array>

#include "../../Presets.hpp"

namespace merutilm::rff2 {
    /** The light colors, and the patterns which have clear boundaries. */
    struct ShdPatternPalettePresets final : Presets::ShaderPresets::PalettePreset {
        enum class Type : uint32_t {
            PASTEL, CANDY, COTTON_CANDY, DUOTONE, TRICOLOR, ZEBRA, CONTOUR_LINES, STAINED_GLASS, MOSAIC, OIL_SLICK
        };

        static constexpr const char *THEME = "Pastel & Patterns";

        // the order is the same as Type
        static constexpr std::array NAMES = {
            "Pastel", "Candy", "Cotton Candy", "Duotone", "Tricolor", "Zebra", "Contour Lines", "Stained Glass",
            "Mosaic", "Oil Slick"
        };

        Type type;

        explicit ShdPatternPalettePresets(Type type);

        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };
} // namespace merutilm::rff2
