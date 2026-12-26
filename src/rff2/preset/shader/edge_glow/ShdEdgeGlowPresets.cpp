//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#include "ShdEdgeGlowPresets.hpp"

namespace merutilm::rff2 {
    ShdEdgeGlowPresets::ShdEdgeGlowPresets(const Type type) : type(type) {}

    std::string ShdEdgeGlowPresets::getName() const { return NAMES[static_cast<size_t>(type)]; }

    ShdEdgeGlowSettings ShdEdgeGlowPresets::genEdgeGlow() const {
        switch (type) {
            using enum Type;
            case NEON:
                return {.strength = 1, .depth = 200, .sharpness = 6, .color = {0.2f, 0.9f, 1}};
            case SOFT:
                return {.strength = 0.3f, .depth = 150, .sharpness = 2, .color = {1, 1, 1}};
            case EMBER:
                return {.strength = 0.8f, .depth = 200, .sharpness = 4, .color = {1, 0.4f, 0.1f}};
            case ICE:
                return {.strength = 0.6f, .depth = 150, .sharpness = 4, .color = {0.6f, 0.8f, 1}};
            default:
                return {};
        }
    }
} // namespace merutilm::rff2
