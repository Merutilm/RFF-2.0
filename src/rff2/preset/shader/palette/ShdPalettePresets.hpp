//
// Created by Merutilm on 2025-05-27.
// Modified by Claude Opus 5.6 on 2026-12-24.
//

#pragma once

#include "../../../settings/ShdPaletteSettings.h"
#include "../../Presets.hpp"


namespace merutilm::rff2::ShdPalettePresets {


    struct Classic1 final : Presets::ShaderPresets::PalettePreset {
        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };

    struct Classic2 final : Presets::ShaderPresets::PalettePreset {
        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };

    struct Azure final : Presets::ShaderPresets::PalettePreset {
        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };

    struct Cinematic final : Presets::ShaderPresets::PalettePreset {
        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };

    struct Desert final : Presets::ShaderPresets::PalettePreset {
        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };


    struct Flame final : Presets::ShaderPresets::PalettePreset {
        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };



    struct LongRandom64 final : Presets::ShaderPresets::PalettePreset {
        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };

    struct LongRainbow7 final : Presets::ShaderPresets::PalettePreset {
        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };


    struct Rainbow final : Presets::ShaderPresets::PalettePreset {
        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };

    // the palettes below have multiple levels, or the powers

    struct Aurora final : Presets::ShaderPresets::PalettePreset {
        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };

    struct Marble final : Presets::ShaderPresets::PalettePreset {
        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };

    struct Neon final : Presets::ShaderPresets::PalettePreset {
        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };

    struct NeonRainbow final : Presets::ShaderPresets::PalettePreset {
        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };

    struct Sediment final : Presets::ShaderPresets::PalettePreset {
        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };

    struct RecursiveEmber final : Presets::ShaderPresets::PalettePreset {
        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };

    struct RecursiveSpectrum final : Presets::ShaderPresets::PalettePreset {
        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };

    /**
     * The colors of the other presets are placed from the period of 1.8e7 to 1e35, and the highest level is repeated with
     * the longer periods. It is for the maps which have both of very large and very small differences of the iterations.
     */
    struct LongStrata final : Presets::ShaderPresets::PalettePreset {
        [[nodiscard]] std::string getName() const override;

        [[nodiscard]] bool isIntervalFixed() const override;

        [[nodiscard]] ShdPaletteSettings genPalette() const override;
    };

    /**
     * Visits all palette presets in the order of the menu.
     * @param func called with the preset
     */
    template<typename F>
    void forEach(F &&func) {
        func(Classic1());
        func(Classic2());
        func(Azure());
        func(Cinematic());
        func(Desert());
        func(Flame());
        func(LongRandom64());
        func(LongRainbow7());
        func(Rainbow());
        func(Aurora());
        func(Marble());
        func(Neon());
        func(NeonRainbow());
        func(Sediment());
        func(RecursiveEmber());
        func(RecursiveSpectrum());
        func(LongStrata());
    }
}
