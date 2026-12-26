//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#include "ShdNaturePalettePresets.hpp"

#include "../../../util/ColorUtils.h"
#include "ShdPalettePresetUtils.hpp"

namespace merutilm::rff2 {
    ShdNaturePalettePresets::ShdNaturePalettePresets(const Type type) : type(type) {}

    std::string ShdNaturePalettePresets::getName() const { return NAMES[static_cast<size_t>(type)]; }

    ShdPaletteSettings ShdNaturePalettePresets::genPalette() const {
        using namespace ShdPalettePresetUtils;
        using enum ShdPaletteColorSource;

        switch (type) {
            using enum Type;
            case OCEAN:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x04203F)},
                                                                   {0.3f, ColorUtils::fromHex(0x0B5A8A)},
                                                                   {0.5f, ColorUtils::fromHex(0x1FA3B8)},
                                                                   {0.62f, ColorUtils::fromHex(0xD8F7F0)},
                                                                   {0.7f, ColorUtils::fromHex(0x2FB5BF)},
                                                                   {0.88f, ColorUtils::fromHex(0x0A3F6B)}})},
                                      {.periodMultiplier = 10, .opacity = 0.35f, .source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x0E7C9E)},
                                                                   {0.35f, ColorUtils::fromHex(0x35D0BA)},
                                                                   {0.65f, ColorUtils::fromHex(0x123C7A)},
                                                                   {0.85f, ColorUtils::fromHex(0x5AA9E6)}})}},
                                     300, 10);

            case DEEP_SEA:
                return createPalette({{.powerBase = 5, .powerCount = 7, .opacity = 0.45f, .source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x01040C)},
                                                                   {0.35f, ColorUtils::fromHex(0x03172E)},
                                                                   {0.55f, ColorUtils::fromHex(0x06405C)},
                                                                   {0.66f, ColorUtils::fromHex(0x19E0C8)},
                                                                   {0.7f, ColorUtils::fromHex(0xC9FFF4)},
                                                                   {0.74f, ColorUtils::fromHex(0x12A5B0)},
                                                                   {0.88f, ColorUtils::fromHex(0x052338)}})}},
                                     250, 10);

            case FOREST:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x0E1F12)},
                                                                   {0.25f, ColorUtils::fromHex(0x1F4D2B)},
                                                                   {0.45f, ColorUtils::fromHex(0x4F8A3C)},
                                                                   {0.6f, ColorUtils::fromHex(0xB9CF6A)},
                                                                   {0.7f, ColorUtils::fromHex(0x6C9A45)},
                                                                   {0.88f, ColorUtils::fromHex(0x3B2E1C)}})},
                                      {.periodMultiplier = 8, .opacity = 0.35f, .source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x2E6B3E)},
                                                                   {0.4f, ColorUtils::fromHex(0xA08A3D)},
                                                                   {0.7f, ColorUtils::fromHex(0x17402F)}})}},
                                     250, 16);

            case AUTUMN:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x4A1A0E)},
                                                                   {0.2f, ColorUtils::fromHex(0xA5351A)},
                                                                   {0.4f, ColorUtils::fromHex(0xE2711D)},
                                                                   {0.55f, ColorUtils::fromHex(0xF9C74F)},
                                                                   {0.7f, ColorUtils::fromHex(0xC8553D)},
                                                                   {0.85f, ColorUtils::fromHex(0x6B2D1A)}})},
                                      {.periodMultiplier = 6, .opacity = 0.35f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0xF4A259, 0x8C1C13, 0x5B7B3A})},
                                      {.periodMultiplier = 10, .opacity = 0.2f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0x7A4B2A, 0xF2D0A4, 0x9B2F2F})}},
                                     250, 20);

            case CHERRY_BLOSSOM:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0xFFF3F6)},
                                                                   {0.25f, ColorUtils::fromHex(0xFFC9DA)},
                                                                   {0.45f, ColorUtils::fromHex(0xF48FB1)},
                                                                   {0.6f, ColorUtils::fromHex(0xB8577E)},
                                                                   {0.7f, ColorUtils::fromHex(0x5B2C3F)},
                                                                   {0.8f, ColorUtils::fromHex(0xD77FA1)},
                                                                   {0.9f, ColorUtils::fromHex(0xFFE3EC)}})}},
                                     300, 8);

            case GLACIER:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0xF4FCFF)},
                                                                   {0.25f, ColorUtils::fromHex(0xBFE6F5)},
                                                                   {0.5f, ColorUtils::fromHex(0x5FB0D6)},
                                                                   {0.7f, ColorUtils::fromHex(0x1F5F92)},
                                                                   {0.82f, ColorUtils::fromHex(0x12365E)},
                                                                   {0.92f, ColorUtils::fromHex(0x8FCDE6)}})},
                                      {.periodMultiplier = 9, .opacity = 0.3f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0xD9F2FF, 0x7FA8D9, 0xA9E4DC})}},
                                     300, 9);

            case SUNSET:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x1B1440)},
                                                                   {0.2f, ColorUtils::fromHex(0x5A1F63)},
                                                                   {0.4f, ColorUtils::fromHex(0xC23B5E)},
                                                                   {0.55f, ColorUtils::fromHex(0xF9803C)},
                                                                   {0.67f, ColorUtils::fromHex(0xFFD479)},
                                                                   {0.78f, ColorUtils::fromHex(0xF2788F)},
                                                                   {0.9f, ColorUtils::fromHex(0x45255F)}})}},
                                     300, 8);

            case DAWN:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x1D2A4D)},
                                                                   {0.3f, ColorUtils::fromHex(0x5E6FA3)},
                                                                   {0.5f, ColorUtils::fromHex(0xC9A0B8)},
                                                                   {0.65f, ColorUtils::fromHex(0xFFD9B8)},
                                                                   {0.75f, ColorUtils::fromHex(0xFFF4DC)},
                                                                   {0.87f, ColorUtils::fromHex(0x8D9CC9)}})},
                                      {.periodMultiplier = 12, .opacity = 0.35f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0xF7A9A8, 0xA5C4F0, 0xFCE3A1})}},
                                     300, 12);

            case LAVENDER:
                return createPalette({{.powerBase = 4, .powerCount = 8, .opacity = 0.3f, .source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x2A1B45)},
                                                                   {0.3f, ColorUtils::fromHex(0x6A4C9C)},
                                                                   {0.5f, ColorUtils::fromHex(0xA78BD4)},
                                                                   {0.64f, ColorUtils::fromHex(0xE9DDFB)},
                                                                   {0.76f, ColorUtils::fromHex(0x9CAF88)},
                                                                   {0.9f, ColorUtils::fromHex(0x4A3B6B)}})}},
                                     250, 12);

            case CORAL_REEF:
                return createPalette({{.source = GRADIENT,
                                       .gradient = createGradient({{0, ColorUtils::fromHex(0x053B50)},
                                                                   {0.22f, ColorUtils::fromHex(0x0FA3A3)},
                                                                   {0.4f, ColorUtils::fromHex(0x7FE3D0)},
                                                                   {0.52f, ColorUtils::fromHex(0xFFF1D6)},
                                                                   {0.64f, ColorUtils::fromHex(0xFF7F6B)},
                                                                   {0.8f, ColorUtils::fromHex(0xD6456B)},
                                                                   {0.92f, ColorUtils::fromHex(0x123A5C)}})},
                                      {.periodMultiplier = 8, .opacity = 0.35f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0xFFB35C, 0x19B5C9, 0xE85D9E})},
                                      {.periodMultiplier = 8, .opacity = 0.2f, .source = GRADIENT,
                                       .gradient = createEvenGradient({0x0B6E8A, 0xFFD9A0, 0x7C4DBD})}},
                                     300, 16);

            default:
                return {};
        }
    }
} // namespace merutilm::rff2
