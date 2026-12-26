//
// Created by Merutilm on 2025-05-28.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#include "ShdBloomPresets.hpp"

namespace merutilm::rff2 {
    ShdBloomPresets::ShdBloomPresets(const Type type) : type(type) {}

    std::string ShdBloomPresets::getName() const { return NAMES[static_cast<size_t>(type)]; }

    ShdBloomSettings ShdBloomPresets::genBloom() const {
        switch (type) {
            using enum Type;
            case HIGHLIGHTED:
                return {0, 0.05f, 0.2f, 1};
            case HIGHLIGHTED_STRONG:
                return {0, 0.08f, 0.4f, 1.5f};
            case WEAK:
                return {0, 0.1f, 0, 0.5f};
            case NORMAL:
                return {0, 0.1f, 0, 1};
            case STRONG:
                return {0, 0.1f, 0, 1.5f};
            case NEON:
                return {0.3f, 0.06f, 0, 1.2f, 1};
            case SOFT_GLOW:
                return {0.4f, 0.15f, 0, 0.6f};
            case PASTEL_GLOW:
                return {0.3f, 0.12f, 0, 0.8f, -0.5f};
            case SPARKLE:
                return {0.75f, 0.03f, 0, 1.2f, 0.3f};
            case OVERDRIVE:
                return {0.2f, 0.12f, 0.1f, 2, 0.4f};
            default:
                return {0, 0, 0, 0};
        }
    }
} // namespace merutilm::rff2
