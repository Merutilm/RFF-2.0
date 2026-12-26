//
// Created by Merutilm on 2025-05-28.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#include "ShdStripePresets.hpp"

namespace merutilm::rff2 {
    ShdStripePresets::ShdStripePresets(const Type type) : type(type) {}

    std::string ShdStripePresets::getName() const { return NAMES[static_cast<size_t>(type)]; }

    ShdStripeSettings ShdStripePresets::genStripe() const {
        switch (type) {
            using enum Type;
            case SLOW_ANIMATED:
                return {ShdStripeType::SINGLE_DIRECTION, 10, 50, 1, 0, 0.5f, ShdIterationColoringMethod::LINEAR};
            case FAST_ANIMATED:
                return {ShdStripeType::SINGLE_DIRECTION, 100, 500, 1, 0, 5, ShdIterationColoringMethod::LINEAR};
            case SMOOTH:
                return {ShdStripeType::SMOOTH, 1, 1, 1, 0, 0.25f, ShdIterationColoringMethod::LINEAR};
            case SMOOTH_TRANSLUCENT:
                return {ShdStripeType::SQUARED, 1, 1, 0.5f, 0, 1, ShdIterationColoringMethod::LINEAR};
            case TRIANGLE_WAVE:
                return {ShdStripeType::TRIANGLE, 10, 50, 0.8f, 0, 0.5f, ShdIterationColoringMethod::LINEAR};
            case PULSE:
                return {ShdStripeType::PULSE, 10, 50, 0.8f, 0, 0.5f, ShdIterationColoringMethod::LINEAR};
            case DOUBLE_LINE:
                return {ShdStripeType::DOUBLE, 20, 100, 0.8f, 0, 0.5f, ShdIterationColoringMethod::LINEAR};
            case CONTOUR_MAP:
                return {ShdStripeType::CONTOUR, 20, 100, 0.8f, 0, 0, ShdIterationColoringMethod::LINEAR, {}, 1, 1, 1.5f};
            case FINE_CONTOUR:
                return {ShdStripeType::CONTOUR, 5, 50, 0.6f, 0, 0, ShdIterationColoringMethod::LINEAR, {}, 1, 1, 0.8f};
            default:
                return {ShdStripeType::NONE, 10, 50, 1, 0, 0, ShdIterationColoringMethod::LINEAR};
        }
    }
} // namespace merutilm::rff2
