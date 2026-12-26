//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#include "ShdToneMappingPresets.hpp"

namespace merutilm::rff2 {
    ShdToneMappingPresets::ShdToneMappingPresets(const Type type) : type(type) {}

    std::string ShdToneMappingPresets::getName() const { return NAMES[static_cast<size_t>(type)]; }

    ShdToneMappingSettings ShdToneMappingPresets::genToneMapping() const {
        switch (type) {
            using enum Type;
            case SOFT:
                return {.knee = 0.8f};
            case MEDIUM:
                return {.knee = 0.6f};
            case STRONG:
                return {.knee = 0.35f};
            default:
                return {};
        }
    }
} // namespace merutilm::rff2
