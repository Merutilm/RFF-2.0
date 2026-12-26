//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#include "ShdRetroPalettePresets.hpp"

#include "../../../util/ColorUtils.h"
#include "ShdPalettePresetUtils.hpp"

namespace merutilm::rff2 {
    ShdRetroPalettePresets::ShdRetroPalettePresets(const Type type) : type(type) {}

    std::string ShdRetroPalettePresets::getName() const { return NAMES[static_cast<size_t>(type)]; }

    ShdPaletteSettings ShdRetroPalettePresets::genPalette() const {
        using namespace ShdPalettePresetUtils;
        using enum ShdGradientInterpolation;
        using enum ShdPaletteColorSource;

        switch (type) {
            using enum Type;
            case GOLD:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x2A1A05)},
                                                                   {0.2f, ColorUtils::fromHex(0x7A5312)},
                                                                   {0.4f, ColorUtils::fromHex(0xC9962B)},
                                                                   {0.5f, ColorUtils::fromHex(0xFFF2B8)},
                                                                   {0.58f, ColorUtils::fromHex(0xE0B040)},
                                                                   {0.75f, ColorUtils::fromHex(0x8F641A)},
                                                                   {0.9f, ColorUtils::fromHex(0x45300C)}})}},
                                     250, 8);

            case SILVER:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x1C1F24)},
                                                                   {0.2f, ColorUtils::fromHex(0x5D646E)},
                                                                   {0.4f, ColorUtils::fromHex(0xAAB2BC)},
                                                                   {0.5f, ColorUtils::fromHex(0xFFFFFF)},
                                                                   {0.56f, ColorUtils::fromHex(0x8C949F)},
                                                                   {0.72f, ColorUtils::fromHex(0xD5DAE0)},
                                                                   {0.88f, ColorUtils::fromHex(0x3B4048)}})},
                                      {.periodMultiplier = 6, .opacity = 0.3f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0xE8EEF5, 0x4B5666, 0xB9C3CF})}},
                                     250, 12);

            case COPPER:
                return createPalette({{.powerBase = 4, .powerCount = 8, .opacity = 0.3f, .source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x1F0D07)},
                                                                   {0.25f, ColorUtils::fromHex(0x6B2E16)},
                                                                   {0.45f, ColorUtils::fromHex(0xB8622F)},
                                                                   {0.56f, ColorUtils::fromHex(0xF7C59F)},
                                                                   {0.66f, ColorUtils::fromHex(0xC46F3B)},
                                                                   {0.8f, ColorUtils::fromHex(0x3E7C6B)},
                                                                   {0.9f, ColorUtils::fromHex(0x2A3F37)}})}},
                                     250, 12);

            case SEPIA:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x20140A)},
                                                                   {0.3f, ColorUtils::fromHex(0x6B4A2B)},
                                                                   {0.55f, ColorUtils::fromHex(0xBF9A6B)},
                                                                   {0.7f, ColorUtils::fromHex(0xF5E6C8)},
                                                                   {0.85f, ColorUtils::fromHex(0x8A6540)}})}},
                                     300, 8);

            case MONOCHROME:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createEvenGradient({0x000000, 0xFFFFFF}, SMOOTH)}},
                                     250, 8);

            case INK:
                return createPalette({{.powerBase = 6, .powerCount = 6, .opacity = 0.4f, .source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0xF7F4EC)},
                                                                   {0.45f, ColorUtils::fromHex(0xE3DED2)},
                                                                   {0.56f, ColorUtils::fromHex(0x8C8A86)},
                                                                   {0.62f, ColorUtils::fromHex(0x16171B)},
                                                                   {0.68f, ColorUtils::fromHex(0x5A5B60)},
                                                                   {0.8f, ColorUtils::fromHex(0xCFCBC0)}})}},
                                     250, 10);

            case BLUEPRINT:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x0B3C7D)},
                                                                   {0.46f, ColorUtils::fromHex(0x1355A8), STEP},
                                                                   {0.47f, ColorUtils::fromHex(0xEAF4FF), STEP},
                                                                   {0.53f, ColorUtils::fromHex(0x1355A8)}})},
                                      {.periodMultiplier = 10, .opacity = 0.35f, .source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x062A5C)},
                                                                   {0.5f, ColorUtils::fromHex(0x1C66BF)},
                                                                   {0.9f, ColorUtils::fromHex(0xEAF4FF), STEP},
                                                                   {0.93f, ColorUtils::fromHex(0x062A5C)}})}},
                                     250, 20);

            case CYBERPUNK:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x0A0216)},
                                                                   {0.3f, ColorUtils::fromHex(0x3A0CA3)},
                                                                   {0.42f, ColorUtils::fromHex(0xF72585)},
                                                                   {0.5f, ColorUtils::fromHex(0xFFE5F4)},
                                                                   {0.56f, ColorUtils::fromHex(0xF72585)},
                                                                   {0.7f, ColorUtils::fromHex(0x12082B)},
                                                                   {0.8f, ColorUtils::fromHex(0x00F0FF)},
                                                                   {0.86f, ColorUtils::fromHex(0x0B4F6C)}})},
                                      {.periodMultiplier = 10, .opacity = 0.3f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0x00F0FF, 0xF9F002, 0xFF2A6D, 0x7700FF})}},
                                     300, 10);

            case SYNTHWAVE:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x14082B)},
                                                                   {0.3f, ColorUtils::fromHex(0x4B1D82)},
                                                                   {0.5f, ColorUtils::fromHex(0xB5179E)},
                                                                   {0.6f, ColorUtils::fromHex(0xFF5DA2)},
                                                                   {0.68f, ColorUtils::fromHex(0xFFC46B)},
                                                                   {0.76f, ColorUtils::fromHex(0xFF5DA2)},
                                                                   {0.88f, ColorUtils::fromHex(0x2A1157)}})},
                                      {.periodMultiplier = 8, .opacity = 0.35f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0x00D4FF, 0xFF3CAC, 0x2B1B78})},
                                      {.periodMultiplier = 8, .opacity = 0.2f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0xFF8A00, 0x7B2FF7})}},
                                     300, 16);

            case VINTAGE_FILM:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x1F2A2E)},
                                                                   {0.3f, ColorUtils::fromHex(0x4F6B66)},
                                                                   {0.5f, ColorUtils::fromHex(0xA8A878)},
                                                                   {0.65f, ColorUtils::fromHex(0xF0DFB8)},
                                                                   {0.78f, ColorUtils::fromHex(0xC9825B)},
                                                                   {0.9f, ColorUtils::fromHex(0x5E3B36)}})},
                                      {.periodMultiplier = 8, .opacity = 0.3f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0xD9A566, 0x3F6C7A, 0x8C4A4A})}},
                                     250, 16);

            default:
                return {};
        }
    }
} // namespace merutilm::rff2
