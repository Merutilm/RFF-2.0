//
// Created by Merutilm on 2025-05-28.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#include "ShdFogPresets.hpp"

namespace merutilm::rff2 {
    ShdFogPresets::ShdFogPresets(const Type type) : type(type) {}

    std::string ShdFogPresets::getName() const { return NAMES[static_cast<size_t>(type)]; }

    ShdFogSettings ShdFogPresets::genFog() const {
        switch (type) {
            using enum Type;
            case LOW:
                return {0.1f, 0.2f};
            case MEDIUM:
                return {0.1f, 0.5f};
            case HIGH:
                return {0.15f, 0.8f};
            case ULTRA:
                return {0.15f, 1};
            case HAZE:
                return {0.25f, 0.35f};
            case DREAMY:
                return {0.05f, 0.7f};
            case WIDE_SOFT:
                return {0.4f, 0.5f};
            case THIN_MIST:
                return {0.03f, 0.3f};
            case DENSE:
                return {0.3f, 0.9f};
            default:
                return {0, 0};
        }
    }
} // namespace merutilm::rff2
