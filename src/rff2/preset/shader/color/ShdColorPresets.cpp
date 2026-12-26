//
// Created by Merutilm on 2025-05-28.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#include "ShdColorPresets.hpp"

namespace merutilm::rff2 {
    ShdColorPresets::ShdColorPresets(const Type type) : type(type) {}

    std::string ShdColorPresets::getName() const { return NAMES[static_cast<size_t>(type)]; }

    ShdColorSettings ShdColorPresets::genColor() const {
        switch (type) {
            using enum Type;
            case WEAK_CONTRAST:
                return {1, 0.1f, 0, 0, 0, 0.1f};
            case HIGH_CONTRAST:
                return {1, 0.1f, 0, 0.2f, 0, 0.25f};
            case DULL:
                return {1, 0.05f, 0, -0.3f, 0, 0.05f};
            case VIVID:
                return {1, 0.2f, 0, 0.5f, 0, 0.05f};
            case WARM_FILM:
                return {1.1f, 0.05f, 0.97f, -0.15f, 0.02f, 0.08f};
            case FADED:
                return {1.15f, 0, 0, -0.35f, 0.06f, -0.15f};
            case PUNCHY:
                return {1, 0.1f, 0, 0.35f, 0, 0.35f};
            case MONOCHROME:
                return {1, 0.05f, 0, -1, 0, 0.15f};
            case NIGHT:
                return {0.75f, -0.15f, 0.03f, -0.25f, -0.03f, 0.1f};
            default:
                return {1, 0, 0, 0, 0, 0};
        }
    }
} // namespace merutilm::rff2
