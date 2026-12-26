//
// Created by Claude Opus 5.6 on 2026-12-23.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <span>

#include "../calc/exponent.hpp"
#include "../calc/rff_math.hpp"

namespace merutilm::rff2 {

    /** The minimum and the maximum iteration of the escaped pixels. */
    struct IterationRange {
        // infinity is unavailable because of -ffast-math
        double logMin = std::numeric_limits<double>::max();
        double logMax = std::numeric_limits<double>::lowest();
        // Difference from the base pixel. It is exact even if the difference is too small to be found in the logarithm.
        dex minDifference = dex::ZERO;
        dex maxDifference = dex::ZERO;
        bool hasDifference = false;
        size_t minIndex = 0; // index of the pixel which has the minimum, minDifference is preferred to logMin

        [[nodiscard]] bool isEmpty() const { return logMin > logMax; }

        /**
         * The pixel is ignored if it is not escaped, or not computed yet.
         * @param difference see ModularIteration::calcDifference()
         */
        void append(const size_t index, const double logIteration, const double logMaxIteration,
                    const std::optional<dex> &difference = std::nullopt) {
            if (logIteration <= 0 || logIteration >= logMaxIteration)
                return;
            const dex value = difference.value_or(dex::ZERO);
            merge({.logMin = logIteration,
                   .logMax = logIteration,
                   .minDifference = value,
                   .maxDifference = value,
                   .hasDifference = difference.has_value(),
                   .minIndex = index});
        }

        void merge(const IterationRange &other) {
            if (other.isEmpty())
                return;
            if (hasDifference == other.hasDifference
                        ? (hasDifference ? other.minDifference < minDifference : other.logMin < logMin)
                        : other.hasDifference)
                minIndex = other.minIndex;

            if (other.hasDifference) {
                minDifference = hasDifference ? std::min(minDifference, other.minDifference) : other.minDifference;
                maxDifference = hasDifference ? std::max(maxDifference, other.maxDifference) : other.maxDifference;
                hasDifference = true;
            }
            logMin = std::min(logMin, other.logMin);
            logMax = std::max(logMax, other.logMax);
        }

        /** Restores the iteration from the logarithm without overflow. Same as log_to_iteration() of the shader. */
        [[nodiscard]] static double toLimitedIteration(const double logIteration) {
            constexpr double MAX_LOG = 300;
            return std::pow(10.0, std::min(logIteration, MAX_LOG));
        }

        /**
         * The difference of two iterations, or 0 if it has no meaning because it is smaller than the error of the
         * logarithm. Same as get_iteration_difference() of the shader.
         */
        [[nodiscard]] static double toLimitedDifference(const double logA, const double logB) {
            constexpr double LOG_ERROR = 1e-15; // the error of the logarithm is proportional to itself
            const double greatest = std::max(logA, logB);
            const double difference = toLimitedIteration(logA) - toLimitedIteration(logB);
            const double error = toLimitedIteration(greatest) * std::max(greatest, 1.0) * LOG_ERROR;
            return std::abs(difference) > error ? difference : 0;
        }

        /** Converts the difference to double without overflow. */
        [[nodiscard]] static double toLimitedDouble(const dex &value) {
            constexpr double LIMIT = 1e300;
            if (rff_math::abs(value) < dex(LIMIT))
                return static_cast<double>(value);
            return value < dex::ZERO ? -LIMIT : LIMIT;
        }

        [[nodiscard]] static IterationRange from(const std::span<const double> logIterations,
                                                 const double logMaxIteration) {
            IterationRange range;
            for (size_t i = 0; i < logIterations.size(); ++i) {
                range.append(i, logIterations[i], logMaxIteration);
            }
            return range;
        }
    };
} // namespace merutilm::rff2
