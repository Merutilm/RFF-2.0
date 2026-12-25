//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "../calc/iteration_types.hpp"
#include "../settings/ShdPaletteSettings.h"
#include "AutoInterval.hpp"
#include "IterationMapView.hpp"
#include "IterationRange.hpp"
#include "ModularIteration.hpp"

namespace merutilm::rff2 {

    /** The value of the pixel, to be sorted. */
    struct IterationSample {
        double value;
        size_t index;

        /**
         * Picks the escaped pixels at regular intervals.
         * @param getValue returns the value of the given pixel index, or empty to ignore the pixel
         * @return the pixels sorted by the value
         */
        template<typename F>
            requires std::is_invocable_r_v<std::optional<double>, F, size_t>
        [[nodiscard]] static std::vector<IterationSample> from(const IterationMapView &map, F &&getValue) {
            constexpr double MAX_SAMPLES = 16384;
            const double length = static_cast<double>(map.width) * map.height;
            const auto step = static_cast<uint32_t>(std::max(1.0, std::ceil(std::sqrt(length / MAX_SAMPLES))));

            std::vector<IterationSample> samples;
            for (uint32_t y = step / 2; y < map.height; y += step) {
                for (uint32_t x = step / 2; x < map.width; x += step) {
                    const size_t index = map.getIndex(x, y);
                    const double logIteration = map.logIterations[index];
                    if (logIteration <= 0 || logIteration >= map.logMaxIteration)
                        continue;
                    if (const std::optional<double> value = getValue(index))
                        samples.push_back({.value = *value, .index = index});
                }
            }
            std::ranges::sort(samples, {}, &IterationSample::value);
            return samples;
        }

        /** @param ratio 0 to 1, position in the sorted pixels. It must not be empty. */
        [[nodiscard]] static const IterationSample &at(const std::span<const IterationSample> samples,
                                                       const double ratio) {
            return samples[static_cast<size_t>(std::round(ratio * static_cast<double>(samples.size() - 1)))];
        }
    };

    /**
     * Converts the iteration to its rank in the image, 0 to 1. The shader has the same table.
     * The rank between two points is interpolated linearly.
     * The rank can be out of the range if it is limited, but the quantile is not affected by the limit.
     */
    class IterationDistribution {
    public:
        struct Point {
            double value;
            double rank;
            double quantile; // 0 to 1, the ratio of the pixels which are lower than this
            double error; // the value of the same iteration can be different by this, because it is rounded
        };

        constexpr static uint32_t MAX_POINTS = 257;
        constexpr static uint32_t MAX_TABLE_SIZE = MAX_POINTS + 2; // Same as PALETTE_RANK_COUNT of the shader

    private:
        std::vector<Point> points; // all of them are increasing, and the values are not duplicated
        double outerSlope = 0; // increment of the rank per iteration, outside the points
        constexpr static double ROUNDING_ERROR = 4 * std::numeric_limits<double>::epsilon(); // relative to the value

    public:
        IterationDistribution() = default;

        explicit IterationDistribution(const std::span<const IterationSample> samples) {
            for (uint32_t i = 0; !samples.empty() && i < MAX_POINTS; ++i) {
                const double rank = static_cast<double>(i) / (MAX_POINTS - 1);
                const double value = IterationSample::at(samples, rank).value;
                points.push_back({.value = value, .rank = rank, .quantile = rank, .error = getRoundingError(value)});
            }
            mergeDuplicates();
        }

        [[nodiscard]] bool isEmpty() const { return points.empty(); }

        [[nodiscard]] const std::vector<Point> &getPoints() const { return points; }

        /**
         * The values and the ranks for the shader. The points extremely far from the others are added to the both ends,
         * because a few pixels which are not sampled can be outside the points.
         */
        [[nodiscard]] std::vector<glm::dvec2> getTable() const {
            if (isEmpty())
                return {};
            constexpr double SLOPE_INFINITY = 1e300;
            const double distance = outerSlope > 1 ? SLOPE_INFINITY / outerSlope : SLOPE_INFINITY;
            const Point &first = points.front();
            const Point &last = points.back();

            std::vector<glm::dvec2> table;
            table.reserve(points.size() + 2);
            table.emplace_back(first.value - distance, first.rank - distance * outerSlope);
            for (const Point &point: points) {
                table.emplace_back(point.value, point.rank);
            }
            table.emplace_back(last.value + distance, last.rank + distance * outerSlope);
            return table;
        }

        /** It must not be empty. */
        [[nodiscard]] double getRank(const double value) const {
            const double outer = value - std::clamp(value, points.front().value, points.back().value);
            return interpolate(points, value, &Point::value, &Point::rank) + outer * outerSlope;
        }

        /**
         * It must not be empty.
         * @return the difference between the rank of (1 - trimRatio) quantile and the rank of trimRatio quantile
         */
        [[nodiscard]] double getRankDifference(const double trimRatio) const {
            return interpolate(points, 1 - trimRatio, &Point::quantile, &Point::rank) -
                   interpolate(points, trimRatio, &Point::quantile, &Point::rank);
        }

        /** Used when the base of the difference is changed. */
        [[nodiscard]] IterationDistribution shifted(const double offset) const {
            IterationDistribution result = *this;
            for (Point &point: result.points) {
                point.value += offset;
                point.error = std::max(point.error, getRoundingError(point.value));
            }
            result.mergeDuplicates();
            return result;
        }

        /**
         * Limits the slope. The rank of two close iterations does not have an exaggerated difference, and the rank keeps
         * increasing where only a few pixels exist.
         * The last rank will be less than 1 if it is limited by the minimum, and greater than 1 by the maximum.
         * @param minInterval the minimum difference of the value to increase the rank by 1
         * @param maxInterval the maximum difference of the value to increase the rank by 1, must not be less than
         * minInterval
         * @param cycles how many times the palette is repeated while the rank is increased by 1
         */
        [[nodiscard]] IterationDistribution limited(const double minInterval, const double maxInterval,
                                                    const double cycles) const {
            if (isEmpty())
                return {};
            IterationDistribution result = *this;
            result.outerSlope = 1 / maxInterval;
            const auto getIncrement = [&](const size_t i) {
                const double difference = points[i].value - points[i - 1].value;
                return std::clamp(points[i].rank - points[i - 1].rank, difference / maxInterval,
                                  difference / minInterval);
            };
            for (size_t i = 1; i < points.size(); ++i) {
                result.points[i].rank = result.points[i - 1].rank + getIncrement(i);
            }

            const size_t middle = &getMiddle() - points.data();
            const double excess = (result.points[middle].rank - points[middle].rank) * cycles;
            if (excess <= 0)
                return result;

            // The rank is extremely large if the lowest pixels are too far, and then the others are not distinguishable.
            // The color is not changed by removing whole cycles, so it is accumulated again from the middle.
            result.points[middle].rank = points[middle].rank + (excess - std::round(excess)) / cycles;
            for (size_t i = middle; i > 0; --i) {
                result.points[i - 1].rank = result.points[i].rank - getIncrement(i);
            }
            for (size_t i = middle + 1; i < points.size(); ++i) {
                result.points[i].rank = result.points[i - 1].rank + getIncrement(i);
            }
            return result;
        }

        /**
         * Moves the ranks, so the lowest value has the same rank as the reference. The values lower than it have the same
         * ranks as the reference. The values of them must have the same base.
         * @param visibleValue the points of the reference are not required if they are lower than this
         */
        [[nodiscard]] IterationDistribution continued(const IterationDistribution &reference,
                                                      const double visibleValue) const {
            if (isEmpty() || reference.isEmpty())
                return isEmpty() ? reference : *this;
            const Point &lowest = points.front();
            const double offset = reference.getRank(lowest.value) - lowest.rank;
            std::vector<Point> merged;
            for (Point point: reference.points) {
                point.quantile = 0; // there are no pixels lower than the lowest value
                if (point.value >= visibleValue && point.value < lowest.value)
                    merged.push_back(point);
            }
            for (Point point: points) {
                point.rank += offset;
                merged.push_back(point);
            }

            IterationDistribution result;
            result.outerSlope = outerSlope;
            const size_t count = std::min<size_t>(merged.size(), MAX_POINTS);
            for (size_t i = 0; i < count; ++i) {
                result.points.push_back(merged[i * (merged.size() - 1) / std::max<size_t>(count - 1, 1)]);
            }
            result.mergeDuplicates();
            return result;
        }

        /** Removes the whole cycles from the ranks, so they are not accumulated. The color is not changed. */
        [[nodiscard]] IterationDistribution withoutWholeCycles(const double cycles) const {
            if (isEmpty())
                return {};
            IterationDistribution result = *this;
            const double offset = std::floor(getMiddle().rank * cycles) / cycles;
            for (Point &point: result.points) {
                point.rank -= offset;
            }
            return result;
        }

    private:
        [[nodiscard]] const Point &getMiddle() const {
            const auto middle = std::ranges::lower_bound(points, 0.5, {}, &Point::quantile);
            return middle == points.end() ? points.back() : *middle;
        }

        [[nodiscard]] static double getRoundingError(const double value) { return std::abs(value) * ROUNDING_ERROR; }

        /**
         * The points which are not distinguishable by the rounding error are merged, and they will be the average.
         * Otherwise, the same iteration of two maps can have totally different ranks.
         */
        void mergeDuplicates() {
            struct Group {
                Point sum;
                double count;
                double end; // the largest value which is not distinguishable from this
            };
            std::vector<Group> groups;
            for (const Point &point: points) {
                Group group = {.sum = point, .count = 1, .end = point.value + point.error};
                while (!groups.empty() && groups.back().end >= point.value - point.error) {
                    const Group &last = groups.back();
                    group.sum.value += last.sum.value;
                    group.sum.rank += last.sum.rank;
                    group.sum.quantile += last.sum.quantile;
                    group.sum.error = std::max(group.sum.error, last.sum.error);
                    group.count += last.count;
                    group.end = std::max(group.end, last.end);
                    groups.pop_back();
                }
                groups.push_back(group);
            }
            points.clear();
            for (const auto &[sum, count, _]: groups) {
                points.push_back({.value = sum.value / count,
                                  .rank = sum.rank / count,
                                  .quantile = sum.quantile / count,
                                  .error = sum.error});
            }
        }

        /** @param from it must be increasing */
        [[nodiscard]] static double interpolate(const std::span<const Point> points, const double value,
                                                double Point::*from, double Point::*to) {
            const auto upper = std::ranges::upper_bound(points, value, {}, from);
            if (upper == points.begin())
                return points.front().*to;
            if (upper == points.end())
                return points.back().*to;
            const Point &a = *std::prev(upper);
            const Point &b = *upper;
            return std::lerp(a.*to, b.*to, (value - a.*from) / (b.*from - a.*from));
        }
    };

    /** What the distribution of the palette depends on, except for the iterations. */
    struct PaletteDistributionSource {
        bool equalize = false;
        double trimRatio = 0; // ignored if equalize is true
        bool fade = false; // whether the range is required to determine the strength of the higher levels
        // of all cycles, 0 if equalize is false because AutoInterval has its own limit
        double minInterval = 0;
        double maxInterval = 0;
        double cycles = 0;
        ShdIterationColoringMethod iterationColoring = ShdIterationColoringMethod::LINEAR;
        ShdPalSingleIterationColoringMethod singleIterationColoring = ShdPalSingleIterationColoringMethod::NORMAL;

        [[nodiscard]] static PaletteDistributionSource from(const ShdPaletteSettings &palette) {
            const bool equalize = palette.isEqualized();
            const auto &[use, minLogInterval, maxLogInterval] = palette.autoInterval;
            const double cycles = equalize ? palette.autoIntervalCycles : 0;
            return {.equalize = equalize,
                    .trimRatio = use && !equalize ? palette.trimRatio : 0,
                    .fade = palette.isFadeRequired(),
                    .minInterval = std::pow(10.0, minLogInterval) * cycles,
                    .maxInterval = std::pow(10.0, std::max(minLogInterval, maxLogInterval)) * cycles,
                    .cycles = cycles / palette.calcTotalMultiplier(),
                    .iterationColoring = palette.iterationColoring,
                    .singleIterationColoring = palette.singleIterationColoring};
        }

        /** Whether the minimum and the maximum are not enough. */
        [[nodiscard]] bool isRequired() const { return equalize || trimRatio > 0 || fade; }

        bool operator==(const PaletteDistributionSource &) const = default;
    };

    /** Prevents a few extreme pixels from determining the color of the whole image. */
    struct PaletteDistribution {
        IterationDistribution ranks; // empty if it is not equalized
        IterationRange range; // the range without the extreme pixels, empty if it is not trimmed
        IterationRange fadeRange; // determines the strength of the levels, empty if it is not required or equalized
        bool modular = false; // whether the values of ranks are generated by ModularIteration
        bool precise = true; // false if the base is too far from the most of the pixels, see refineBase()

        [[nodiscard]] bool isEmpty() const { return ranks.isEmpty() && range.isEmpty() && fadeRange.isEmpty(); }

        /** @param paletteModular the modular values of the palette, unused if the channel is inactive */
        [[nodiscard]] static PaletteDistribution from(const PaletteDistributionSource &source,
                                                      const ModularIteration &modularIteration,
                                                      const IterationMapView &map,
                                                      const std::span<const double> paletteModular) {
            if (source.equalize) {
                const bool modular = modularIteration.getKey().isActive(static_cast<size_t>(ModularChannel::PALETTE));
                const auto samples = IterationSample::from(map, [&](const size_t i) -> std::optional<double> {
                    return modular ? paletteModular[i] : toPaletteIteration(source, map.logIterations[i]);
                });
                return {.ranks = IterationDistribution(samples).limited(source.minInterval, source.maxInterval, source.cycles),
                        .modular = modular,
                        .precise = isPrecise(samples)};
            }
            if (!source.isRequired())
                return {};

            // the difference cannot be found from the logarithms if the iterations are too large
            ModularIteration fadeIteration;
            const bool baseRequired = source.fade && modularIteration.getBase().isEmpty();
            if (baseRequired) {
                fadeIteration = modularIteration;
                fadeIteration.setBase(IterationBase::from(map));
                if (!fadeIteration.getBase().isEmpty())
                    refineBase(fadeIteration, map);
            }
            const ModularIteration &iteration = baseRequired ? fadeIteration : modularIteration;
            const bool hasBase = !iteration.getBase().isEmpty();
            const auto samples = IterationSample::from(map, [&](const size_t i) {
                return hasBase ? getLimitedDifference(iteration, map, i) : std::optional(map.logIterations[i]);
            });
            if (samples.empty())
                return {};
            const auto createRange = [&](const double trimRatio) {
                IterationRange range;
                for (const double ratio: {trimRatio, 1 - trimRatio}) {
                    const size_t index = IterationSample::at(samples, ratio).index;
                    range.append(index, map.logIterations[index], map.logMaxIteration,
                                 hasBase ? iteration.calcDifference(map, index) : std::nullopt);
                }
                return range;
            };
            return {.range = source.trimRatio > 0 ? createRange(source.trimRatio) : IterationRange(),
                    .fadeRange =
                            source.fade ? createRange(Constants::Fractal::PALETTE_FADE_TRIM_RATIO) : IterationRange(),
                    .precise = !hasBase || isPrecise(samples)};
        }

        /**
         * The strength of each layer, 0 to its opacity. It is reduced if the period is longer than the image, except for
         * the lowest layer.
         * @param length the interval of the lowest level, unused if it is equalized
         */
        [[nodiscard]] std::vector<float> createStrengths(const ShdPaletteSettings &palette, const double length) const {
            const std::vector<ShdPaletteLayer> layers = palette.createLayers();
            const bool fade = palette.isFadeRequired() && !(ranks.isEmpty() && fadeRange.isEmpty());
            const double repetition = fade ? calcRepetition(palette, length) : 0;
            std::vector<float> strengths(layers.size());
            for (size_t i = 0; i < layers.size(); ++i) {
                // the lowest layer is not transparent, but the opacity is used after the levels are looped
                float strength = i > 0 ? layers[i].opacity : 1;
                if (fade && i > 0)
                    strength *= calcFadeRatio(repetition / layers[i].period);
                strengths[i] = strength;
            }
            return strengths;
        }

        /**
         * The difference is stored to double, so the pixels are not distinguishable if the base is an extreme pixel.
         * The base is moved to the median pixel until it is precise enough. The base must exist.
         * @return true if the base is changed, the modular values must be generated again
         */
        static bool refineBase(ModularIteration &modularIteration, const IterationMapView &map) {
            constexpr int MAX_STEPS = 4; // the error is multiplied by 2^-52 for each step
            const dex offset = modularIteration.getBase().offset;
            bool changed = false;
            for (int i = 0; i < MAX_STEPS; ++i) {
                const auto samples = IterationSample::from(
                        map, [&](const size_t p) { return getLimitedDifference(modularIteration, map, p); });
                if (samples.empty() || isPrecise(samples))
                    break;
                const auto raw = map.getIterations(IterationSample::at(samples, 0.5).index);
                modularIteration.setBase({.iterations = {raw.begin(), raw.end()}, .offset = offset});
                changed = true;
            }
            return changed;
        }

    private:
        /** How many times the lowest level is repeated in the image. fadeRange or ranks must exist. */
        [[nodiscard]] double calcRepetition(const ShdPaletteSettings &palette, const double length) const {
            constexpr double TRIM_RATIO = Constants::Fractal::PALETTE_FADE_TRIM_RATIO;
            const double trimmed =
                    ranks.isEmpty()
                            ? std::pow(10.0, AutoInterval::calcLogLength(palette.iterationColoring, fadeRange) -
                                                     std::log10(length))
                            : ranks.getRankDifference(TRIM_RATIO) * palette.autoIntervalCycles;
            return trimmed / (1 - 2 * TRIM_RATIO);
        }

        /** 0 if the period is repeated less than 0.1 times, 1 if it is repeated 1 or more times. */
        [[nodiscard]] static float calcFadeRatio(const double repetition) {
            constexpr double MIN_REPETITION = 0.1;
            const double ratio = std::clamp(std::log10(std::max(repetition, MIN_REPETITION)) + 1, 0.0, 1.0);
            return static_cast<float>(ratio * ratio * (3 - 2 * ratio));
        }

        /** Whether the pixels are distinguishable, or the base is not required to be moved. */
        [[nodiscard]] static bool isPrecise(const std::span<const IterationSample> samples) {
            constexpr int SLICES = 8;
            constexpr double REQUIRED_STEPS = 1000; // for each slice
            constexpr double MIN_WIDTH = 1e-6; // the pixels can have the same iteration
            // the value of the base is 0
            if (samples.empty() || (IterationSample::at(samples, 0.25).value <= 0 &&
                                    IterationSample::at(samples, 0.75).value >= 0))
                return true;

            bool precise = true;
            for (int i = 0; i < SLICES; ++i) {
                const double begin = IterationSample::at(samples, static_cast<double>(i) / SLICES).value;
                const double end = IterationSample::at(samples, static_cast<double>(i + 1) / SLICES).value;
                const double error =
                        std::max(std::abs(begin), std::abs(end)) * std::numeric_limits<double>::epsilon();
                precise &= error * REQUIRED_STEPS < std::max(end - begin, MIN_WIDTH);
            }
            return precise;
        }

        [[nodiscard]] static std::optional<double> getLimitedDifference(const ModularIteration &modularIteration,
                                                                        const IterationMapView &map, const size_t index) {
            const std::optional<dex> difference = modularIteration.calcDifference(map, index);
            return difference ? std::optional(IterationRange::toLimitedDouble(*difference)) : std::nullopt;
        }

        /** Same as palette_get_color() of the shader, if the modular iteration is not used. */
        [[nodiscard]] static double toPaletteIteration(const PaletteDistributionSource &source,
                                                       const double logIteration) {
            const double iteration = AutoInterval::toColoringUnit(source.iterationColoring, logIteration);
            const double decimal = iteration - std::floor(iteration);
            switch (source.singleIterationColoring) {
                using enum ShdPalSingleIterationColoringMethod;
                case NONE:
                    return iteration - decimal;
                case REVERSED:
                    return iteration + 1 - 2 * decimal;
                default:
                    return iteration;
            }
        }
    };
} // namespace merutilm::rff2
