//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#include "ShdPatternPalettePresets.hpp"

#include "../../../util/ColorUtils.h"
#include "ShdPalettePresetUtils.hpp"

namespace merutilm::rff2 {
    ShdPatternPalettePresets::ShdPatternPalettePresets(const Type type) : type(type) {}

    std::string ShdPatternPalettePresets::getName() const { return NAMES[static_cast<size_t>(type)]; }

    ShdPaletteSettings ShdPatternPalettePresets::genPalette() const {
        using namespace ShdPalettePresetUtils;
        using enum ShdGradientInterpolation;
        using enum ShdPaletteColorSource;

        switch (type) {
            using enum Type;
            case PASTEL:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createEvenGradient({0xFFB8CB, 0xFFD9A0, 0xFBF59B, 0xB5F2A8,
                                                                       0xA6D4FF, 0xCBB4FF})}},
                                     300, 6);

            case CANDY:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createEvenGradient({0xFF3B6B, 0xFFFFFF, 0x2ED3B0, 0xFFFFFF,
                                                                       0xFFC53A, 0xFFFFFF}, STEP)}},
                                     300, 8);

            case COTTON_CANDY:
                return createPalette({{.source = WAVE,
                                       .wave = {.center = {0.78f, 0.68f, 0.9f}, .amplitude = {0.22f, 0.26f, 0.1f},
                                                .frequency = {1, 1, 1}, .phase = {0, 0.5f, 0.25f}}},
                                      {.periodMultiplier = 6, .opacity = 0.3f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0xFF9ED0, 0x8FD0FF, 0xFFF3FA})}},
                                     300, 12);

            case DUOTONE:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createEvenGradient({0x0D2C54, 0xFF9F43}, SMOOTH)}},
                                     250, 8);

            case TRICOLOR:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createEvenGradient({0x1D3557, 0xF1FAEE, 0xE63946}, STEP)}},
                                     250, 8);

            case ZEBRA:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createEvenGradient({0x0C0C0C, 0xF5F5F5}, STEP)}},
                                     250, 12);

            case CONTOUR_LINES:
                // the lines are on the map which is colored by the altitude
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0xF3EAD3), STEP},
                                                                   {0.88f, ColorUtils::fromHex(0x6B4A2B), STEP}})},
                                      {.periodMultiplier = 15, .opacity = 0.5f, .source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x7FB7BE)},
                                                                   {0.25f, ColorUtils::fromHex(0x8FB996)},
                                                                   {0.5f, ColorUtils::fromHex(0xE9D8A6)},
                                                                   {0.75f, ColorUtils::fromHex(0xCA7A42)},
                                                                   {0.9f, ColorUtils::fromHex(0xF8F4E3)}})}},
                                     100, 30);

            case STAINED_GLASS:
                // the colors are separated by the lead
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x0A0A0C), STEP},
                                                                   {0.023f, ColorUtils::fromHex(0xB3122B), STEP},
                                                                   {0.167f, ColorUtils::fromHex(0x0A0A0C), STEP},
                                                                   {0.19f, ColorUtils::fromHex(0xF2A900), STEP},
                                                                   {0.333f, ColorUtils::fromHex(0x0A0A0C), STEP},
                                                                   {0.357f, ColorUtils::fromHex(0x1E8A4C), STEP},
                                                                   {0.5f, ColorUtils::fromHex(0x0A0A0C), STEP},
                                                                   {0.523f, ColorUtils::fromHex(0x1557B0), STEP},
                                                                   {0.667f, ColorUtils::fromHex(0x0A0A0C), STEP},
                                                                   {0.69f, ColorUtils::fromHex(0x6A2C91), STEP},
                                                                   {0.833f, ColorUtils::fromHex(0x0A0A0C), STEP},
                                                                   {0.857f, ColorUtils::fromHex(0xE0642A), STEP}})},
                                      {.periodMultiplier = 7, .opacity = 0.3f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0xFFE9A8, 0x2B5FB8, 0xC43A5E, 0x2E9E7A}, STEP)}},
                                     400, 8);

            case MOSAIC:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createEvenGradient({0x2A6F97, 0xE9C46A, 0xF4F1DE, 0xE76F51,
                                                                       0x264653, 0x81B29A, 0xF2CC8F, 0x9C3D54}, STEP)},
                                      {.periodMultiplier = 5, .opacity = 0.35f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0x1D3557, 0xF1E3C6, 0xC8553D, 0x4C9F9B}, STEP)},
                                      {.periodMultiplier = 7, .opacity = 0.2f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0xF7F0DC, 0x23395B, 0xD98E4A}, STEP)}},
                                     400, 10);

            case OIL_SLICK:
                return createPalette({{.powerBase = 5, .powerCount = 6, .opacity = 0.4f, .source = WAVE,
                                       .wave = {.center = {0.35f, 0.3f, 0.4f}, .amplitude = {0.32f, 0.28f, 0.35f},
                                                .frequency = {2, 3, 2}, .phase = {0, 0.33f, 0.6f}}}},
                                     300, 8);

            default:
                return {};
        }
    }
} // namespace merutilm::rff2
