//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#include "ShdCosmosPalettePresets.hpp"

#include "../../../util/ColorUtils.h"
#include "ShdPalettePresetUtils.hpp"

namespace merutilm::rff2 {
    ShdCosmosPalettePresets::ShdCosmosPalettePresets(const Type type) : type(type) {}

    std::string ShdCosmosPalettePresets::getName() const { return NAMES[static_cast<size_t>(type)]; }

    ShdPaletteSettings ShdCosmosPalettePresets::genPalette() const {
        using namespace ShdPalettePresetUtils;
        using enum ShdGradientInterpolation;
        using enum ShdPaletteColorSource;

        switch (type) {
            using enum Type;
            case LAVA:
                return createPalette({{.powerBase = 5, .powerCount = 7, .opacity = 0.3f, .source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x0A0303)},
                                                                   {0.35f, ColorUtils::fromHex(0x2B0806)},
                                                                   {0.5f, ColorUtils::fromHex(0x8E1A08)},
                                                                   {0.62f, ColorUtils::fromHex(0xF2500F)},
                                                                   {0.7f, ColorUtils::fromHex(0xFFD23C)},
                                                                   {0.76f, ColorUtils::fromHex(0xE8400C)},
                                                                   {0.88f, ColorUtils::fromHex(0x3A0B07)}})}},
                                     250, 10);

            case INFERNO:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x000004)},
                                                                   {0.15f, ColorUtils::fromHex(0x320A5E)},
                                                                   {0.3f, ColorUtils::fromHex(0x781C6D)},
                                                                   {0.42f, ColorUtils::fromHex(0xBC3754)},
                                                                   {0.54f, ColorUtils::fromHex(0xED6925)},
                                                                   {0.66f, ColorUtils::fromHex(0xFBB61A)},
                                                                   {0.74f, ColorUtils::fromHex(0xFCFFA4)},
                                                                   {0.86f, ColorUtils::fromHex(0x9B2964)},
                                                                   {0.94f, ColorUtils::fromHex(0x280B53)}})}},
                                     300, 8);

            case PLASMA:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x0D0887)},
                                                                   {0.16f, ColorUtils::fromHex(0x6A00A8)},
                                                                   {0.32f, ColorUtils::fromHex(0xB12A90)},
                                                                   {0.46f, ColorUtils::fromHex(0xE16462)},
                                                                   {0.6f, ColorUtils::fromHex(0xFCA636)},
                                                                   {0.7f, ColorUtils::fromHex(0xF0F921)},
                                                                   {0.8f, ColorUtils::fromHex(0xE16462)},
                                                                   {0.91f, ColorUtils::fromHex(0x5B02A3)}})}},
                                     300, 8);

            case NEBULA:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x080414)},
                                                                   {0.28f, ColorUtils::fromHex(0x2B1055)},
                                                                   {0.46f, ColorUtils::fromHex(0x7B2D8E)},
                                                                   {0.58f, ColorUtils::fromHex(0xE05A9C)},
                                                                   {0.66f, ColorUtils::fromHex(0xFFD6E8)},
                                                                   {0.76f, ColorUtils::fromHex(0x4E6FD8)},
                                                                   {0.9f, ColorUtils::fromHex(0x101A48)}})},
                                      {.periodMultiplier = 7, .opacity = 0.4f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0x1FB6C9, 0xC13C8C, 0x2A1A66})},
                                      {.periodMultiplier = 9, .opacity = 0.25f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0xFF9E5E, 0x3A2A8C, 0x46E0C0})}},
                                     300, 18);

            case GALAXY:
                return createPalette({{.powerBase = 8, .powerCount = 5, .opacity = 0.4f, .source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x03030C)},
                                                                   {0.4f, ColorUtils::fromHex(0x121A3F)},
                                                                   {0.55f, ColorUtils::fromHex(0x3F4FA0)},
                                                                   {0.64f, ColorUtils::fromHex(0xBFC8FF)},
                                                                   {0.68f, ColorUtils::fromHex(0xFFF8E7)},
                                                                   {0.73f, ColorUtils::fromHex(0xD9A86C)},
                                                                   {0.86f, ColorUtils::fromHex(0x33204A)}})}},
                                     300, 8);

            case SUPERNOVA:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x05060F)},
                                                                   {0.35f, ColorUtils::fromHex(0x0E2A5C)},
                                                                   {0.47f, ColorUtils::fromHex(0x3FA9F5)},
                                                                   {0.53f, ColorUtils::fromHex(0xFFFFFF)},
                                                                   {0.6f, ColorUtils::fromHex(0xFFD166)},
                                                                   {0.7f, ColorUtils::fromHex(0xEF476F)},
                                                                   {0.84f, ColorUtils::fromHex(0x3A0F3D)}})},
                                      {.periodMultiplier = 15, .opacity = 0.35f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0xFF6B35, 0x2D7DD2, 0x7A28CB, 0xF45D9C})}},
                                     300, 15);

            case AMETHYST:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x1B0A2E)},
                                                                   {0.2f, ColorUtils::fromHex(0x4B1D78)},
                                                                   {0.4f, ColorUtils::fromHex(0x8E4FC9), SMOOTH},
                                                                   {0.5f, ColorUtils::fromHex(0xE6CFFF), SMOOTH},
                                                                   {0.56f, ColorUtils::fromHex(0x7A3DB5)},
                                                                   {0.8f, ColorUtils::fromHex(0x35145A)}})}},
                                     250, 8);

            case EMERALD:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x02160E)},
                                                                   {0.25f, ColorUtils::fromHex(0x06492F)},
                                                                   {0.45f, ColorUtils::fromHex(0x0E9F6E)},
                                                                   {0.54f, ColorUtils::fromHex(0xC8FFE4)},
                                                                   {0.62f, ColorUtils::fromHex(0x12805A)},
                                                                   {0.85f, ColorUtils::fromHex(0x043524)}})},
                                      {.periodMultiplier = 8, .opacity = 0.3f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0x17C3B2, 0x0B6E4F, 0xD4E157})}},
                                     250, 16);

            case OPAL:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0xF4F7F8)},
                                                                   {0.2f, ColorUtils::fromHex(0x9ED9D2)},
                                                                   {0.38f, ColorUtils::fromHex(0x4E8FA8)},
                                                                   {0.5f, ColorUtils::fromHex(0xF9D5E2)},
                                                                   {0.66f, ColorUtils::fromHex(0xB79AE0)},
                                                                   {0.8f, ColorUtils::fromHex(0xFFE6B8)},
                                                                   {0.9f, ColorUtils::fromHex(0xE08FA8)}})},
                                      {.periodMultiplier = 5, .opacity = 0.35f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0x5FD6C4, 0xFF86B4, 0x86A6FF, 0xFFD66E})},
                                      {.periodMultiplier = 7, .opacity = 0.25f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0x2FA3B0, 0xA070E0, 0xFF7A55})}},
                                     300, 15);

            case OBSIDIAN_GOLD:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x07070A)},
                                                                   {0.42f, ColorUtils::fromHex(0x17161C)},
                                                                   {0.48f, ColorUtils::fromHex(0x8A6420)},
                                                                   {0.5f, ColorUtils::fromHex(0xFFE39A)},
                                                                   {0.52f, ColorUtils::fromHex(0xB98A2E)},
                                                                   {0.58f, ColorUtils::fromHex(0x1C1A1F)},
                                                                   {0.8f, ColorUtils::fromHex(0x0D0C11)}})}},
                                     250, 10);

            default:
                return {};
        }
    }
} // namespace merutilm::rff2
