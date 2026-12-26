//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#include "ShdLightRaysPresets.hpp"

namespace merutilm::rff2 {
    ShdLightRaysPresets::ShdLightRaysPresets(const Type type) : type(type) {}

    std::string ShdLightRaysPresets::getName() const { return NAMES[static_cast<size_t>(type)]; }

    ShdLightRaysSettings ShdLightRaysPresets::genLightRays() const {
        switch (type) {
            using enum Type;
            case SUBTLE:
                return {.intensity = 0.4f, .length = 0.4f, .decay = 0.97f};
            case SUNBEAM:
                return {.intensity = 1, .length = 0.6f, .decay = 0.97f, .center = {0.5f, 0}};
            case LONG_RAYS:
                return {.intensity = 0.9f, .length = 0.95f, .decay = 0.985f};
            case BURST:
                return {.intensity = 2, .length = 0.7f, .decay = 0.95f};
            default:
                return {};
        }
    }
} // namespace merutilm::rff2
