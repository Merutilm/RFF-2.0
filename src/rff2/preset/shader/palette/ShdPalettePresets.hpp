//
// Created by Merutilm on 2025-05-27.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once

#include "ShdCosmosPalettePresets.hpp"
#include "ShdLegacyPalettePresets.hpp"
#include "ShdNaturePalettePresets.hpp"
#include "ShdPatternPalettePresets.hpp"
#include "ShdRetroPalettePresets.hpp"


namespace merutilm::rff2::ShdPalettePresets {

    /** Visits the palettes of a single theme. See forEach() */
    template<typename Theme, typename H, typename F>
    void forEachOf(H &&header, F &&func) {
        header(Theme::THEME);
        for (size_t i = 0; i < Theme::NAMES.size(); ++i) {
            func(Theme(static_cast<Theme::Type>(i)));
        }
    }

    /**
     * Visits all palette presets in the order of the menu.
     * @param header called with the name of the theme, before its presets
     * @param func called with the preset
     */
    template<typename H, typename F>
    void forEach(H &&header, F &&func) {
        forEachOf<ShdLegacyPalettePresets>(header, func);
        forEachOf<ShdNaturePalettePresets>(header, func);
        forEachOf<ShdCosmosPalettePresets>(header, func);
        forEachOf<ShdRetroPalettePresets>(header, func);
        forEachOf<ShdPatternPalettePresets>(header, func);
    }
}
