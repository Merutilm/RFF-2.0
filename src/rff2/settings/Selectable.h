//
// Created by Merutilm on 2025-05-04.
// Modified by Claude Opus 5.6 on 2026-12-24.
//

#pragma once
#include <string>
#include <vector>

#include "../util/FrtDecimalizeIterationMethodUtil.h"
#include "PerturbationMainIterator.hpp"
#include "ShdIterationColoringMethod.hpp"
#include "ShdPalSingleIterationColoringMethod.h"
#include "ShdPaletteLevel.hpp"
#include "ShdStripeType.h"


namespace merutilm::rff2 {
    struct Selectable {
        template<typename E> requires std::is_enum_v<E>
        static std::vector<E> values() {
            if constexpr (std::is_same_v<E, ShdIterationColoringMethod>) {
                using enum ShdIterationColoringMethod;
                return {
                    LINEAR,
                    SQUARE_ROOT,
                    LOG
                };
            }
            if constexpr (std::is_same_v<E, ShdPalSingleIterationColoringMethod>) {
                using enum ShdPalSingleIterationColoringMethod;
                return {
                    NONE,
                    NORMAL,
                    REVERSED
                };
            }
            if constexpr (std::is_same_v<E, ShdStripeType>) {
                using enum ShdStripeType;
                return {
                    NONE,
                    SINGLE_DIRECTION,
                    SMOOTH,
                    SQUARED
                };
            }
            if constexpr (std::is_same_v<E, ShdPaletteColorSource>) {
                using enum ShdPaletteColorSource;
                return {
                    COLOR_LIST,
                    GRADIENT,
                    WAVE
                };
            }
            if constexpr (std::is_same_v<E, ShdGradientInterpolation>) {
                using enum ShdGradientInterpolation;
                return {
                    LINEAR,
                    SMOOTH,
                    STEP
                };
            }
            if constexpr (std::is_same_v<E, ShdGradientColorSpace>) {
                using enum ShdGradientColorSpace;
                return {
                    SRGB,
                    OKLAB,
                    HSV
                };
            }
            if constexpr (std::is_same_v<E, PerturbationMainIterator>) {
                using enum PerturbationMainIterator;
                return {
                    CPU,
                    GPU
                };
            }
            return {};
        }

        template<typename E> requires std::is_enum_v<E>
        static const char * toString(const E &value) {
            if constexpr (std::is_same_v<E, ShdIterationColoringMethod>) {
                switch (value) {
                    using enum ShdIterationColoringMethod;
                    case LINEAR: return "Linear";
                    case SQUARE_ROOT: return "Square root";
                    case LOG: return "Log";
                    default: break;
                }
            }
            if constexpr (std::is_same_v<E, ShdPalSingleIterationColoringMethod>) {
                switch (value) {
                    using enum ShdPalSingleIterationColoringMethod;
                    case NONE: return "None";
                    case NORMAL: return "Normal";
                    case REVERSED: return "Reversed";
                    default: break;
                }
            }
            if constexpr (std::is_same_v<E, ShdStripeType>) {
                switch (value) {
                    using enum ShdStripeType;
                    case NONE: return "None";
                    case SINGLE_DIRECTION: return "Single Direction";
                    case SMOOTH: return "Smooth";
                    case SQUARED: return "Squared";
                    default: break;
                }
            }
            if constexpr (std::is_same_v<E, ShdPaletteColorSource>) {
                switch (value) {
                    using enum ShdPaletteColorSource;
                    case COLOR_LIST: return "Color List";
                    case GRADIENT: return "Gradient";
                    case WAVE: return "Wave";
                    default: break;
                }
            }
            if constexpr (std::is_same_v<E, ShdGradientInterpolation>) {
                switch (value) {
                    using enum ShdGradientInterpolation;
                    case LINEAR: return "Linear";
                    case SMOOTH: return "Smooth";
                    case STEP: return "Step";
                    default: break;
                }
            }
            if constexpr (std::is_same_v<E, ShdGradientColorSpace>) {
                switch (value) {
                    using enum ShdGradientColorSpace;
                    case SRGB: return "sRGB";
                    case OKLAB: return "Oklab";
                    case HSV: return "HSV";
                    default: break;
                }
            }
            if constexpr (std::is_same_v<E, PerturbationMainIterator>) {
                switch (value) {
                    using enum PerturbationMainIterator;
                    case CPU: return "CPU";
                    case GPU: return "GPU";
                    default: break;
                }
            }

            return "Unknown Symbol";
        }
    };
}