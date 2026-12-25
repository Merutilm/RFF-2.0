//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <span>
#include <vector>

#include "OrbitProfile.hpp"

namespace merutilm::rff2 {

    /** Skips the iterations from the return, by using the polynomial instead of them. */
    struct PrefixJump {
        itt::ref start = 0;
        itt::ref length = 0;
        size_t mapIndex = 0;
        uint32_t degree = 0;
    };

    /** How to calculate z_length from z_1. The iterations between the jumps are calculated directly. */
    struct OrbitPlan {
        itt::ref length = 0;
        std::vector<PrefixJump> jumps;
        double work = 0; // the number of multiplications

        /** The same orbit, but it ends earlier. */
        [[nodiscard]] OrbitPlan cut(const itt::ref newLength) const {
            const auto end = std::ranges::find_if(
                    jumps, [newLength](const PrefixJump &jump) { return jump.start + jump.length > newLength; });
            return {.length = newLength, .jumps = std::vector(jumps.begin(), end)};
        }
    };

    /** How to create the polynomial. It is not used by any jump if there are no nodes. */
    struct PrefixMapPlan {
        OrbitPrefix prefix;
        OrbitPlan orbit; // of each node
        uint32_t nodeCount = 0;
        double logMaxInput = std::numeric_limits<double>::lowest(); // log10 of maximum |u|
        double logMinGain = std::numeric_limits<double>::max(); // the error is amplified at least by this before the jump
    };

    struct LocatePlan {
        std::vector<PrefixMapPlan> maps; // from the shortest one, it can jump by using the shorter ones
        OrbitPlan orbit; // from the beginning to the period
        double work = 0;
    };

    /** Decides which polynomials are created and where they are used. It only compares the amount of calculations. */
    class PrefixPlanner {
        static constexpr double LOG_INPUT_MARGIN = 0.6; // c is moved, so z^2 can be 4 times larger
        static constexpr double MIN_DIGITS_PER_DEGREE = 3;
        static constexpr uint32_t MAX_DEGREE = 400;
        static constexpr uint32_t DEGREE_REFINEMENTS = 3;

        static constexpr double INTERPOLATION_WORK = 0.05; // compared to the multiplication
        static constexpr double MIN_WORK_REDUCTION = 0.02;
        static constexpr uint32_t SELECTION_PASSES = 2;

        const OrbitProfile &profile;
        const uint32_t threads;
        std::vector<OrbitPrefix> selected; // from the shortest one

    public:
        explicit PrefixPlanner(const OrbitProfile &profile, const uint32_t threads) :
            profile(profile), threads(threads) {}

        /** Adds the prefixes one by one, only if the total work is reduced. */
        void selectPrefixes(const double digits) {
            selected.clear();
            double minWork = createPlan(digits).work;

            for (uint32_t pass = 0; pass < SELECTION_PASSES; ++pass) {
                for (const OrbitPrefix &prefix: profile.getPrefixes()) {
                    minWork = trySelectPrefix(prefix, digits, minWork);
                }
            }
        }

        /** @param digits required digits of z at the beginning of the orbit */
        [[nodiscard]] LocatePlan createPlan(const double digits) const {
            LocatePlan result;
            for (const OrbitPrefix &prefix: selected) {
                result.maps.push_back({.prefix = prefix});
            }

            result.orbit = planOrbit(profile.getPeriod(), digits, selected);
            result.work = result.orbit.work;
            requestMaps(result, result.orbit, 0);

            // The longer one determines how precise the shorter ones should be.
            for (size_t i = result.maps.size(); i > 0; --i) {
                PrefixMapPlan &map = result.maps[i - 1];
                if (map.nodeCount > 0) {
                    map.orbit = planOrbit(map.prefix.length, digits - map.logMinGain, std::span(selected).first(i - 1));
                    result.work += calcMapWork(map);
                    requestMaps(result, map.orbit, map.logMinGain);
                }
            }
            return result;
        }

    private:
        [[nodiscard]] double trySelectPrefix(const OrbitPrefix &prefix, const double digits, const double minWork) {
            const auto position = std::ranges::lower_bound(selected, prefix.length, {}, &OrbitPrefix::length);
            if (position != selected.end() && position->length == prefix.length)
                return minWork;

            const auto inserted = selected.insert(position, prefix);
            const double work = createPlan(digits).work;
            if (work < minWork * (1 - MIN_WORK_REDUCTION))
                return work;

            selected.erase(inserted);
            return minWork;
        }

        [[nodiscard]] OrbitPlan planOrbit(const itt::ref length, const double digits,
                                          const std::span<const OrbitPrefix> prefixes) const {
            OrbitPlan result = {.length = length};
            itt::ref current = 1;

            for (const OrbitReturn &orbitReturn: profile.getReturns()) {
                if (orbitReturn.iteration >= length)
                    break;

                // the returns in the previous jump are already skipped
                const auto jump = orbitReturn.iteration >= current
                                          ? findLongestJump(orbitReturn, length, digits, prefixes)
                                          : std::nullopt;
                if (jump) {
                    result.jumps.push_back(*jump);
                    result.work += static_cast<double>(jump->start - current + jump->degree + 1);
                    current = jump->start + jump->length;
                }
            }
            result.work += static_cast<double>(length - current);
            return result;
        }

        [[nodiscard]] static std::optional<PrefixJump> findLongestJump(const OrbitReturn &orbitReturn,
                                                                       const itt::ref orbitLength, const double digits,
                                                                       const std::span<const OrbitPrefix> prefixes) {
            for (size_t i = prefixes.size(); i > 0; --i) {
                const OrbitPrefix &prefix = prefixes[i - 1];
                const bool fits = orbitReturn.iteration + prefix.length <= orbitLength;
                const uint32_t degree = fits ? calcDegree(orbitReturn, prefix, digits) : 0;

                if (degree > 0)
                    return PrefixJump{orbitReturn.iteration, prefix.length, i - 1, degree};
            }
            return std::nullopt;
        }

        /** Returns the required degree of the polynomial, 0 if it is useless. */
        [[nodiscard]] static uint32_t calcDegree(const OrbitReturn &orbitReturn, const OrbitPrefix &prefix,
                                                 const double digits) {
            const double logInput = calcLogMaxInput(orbitReturn);
            const double digitsPerDegree = -logInput - prefix.logInverseRadius;
            if (digitsPerDegree < MIN_DIGITS_PER_DEGREE)
                return 0;

            const double requiredDigits = digits - orbitReturn.logNextGain + orbitReturn.logZ * 2;
            double degree = 1;
            for (uint32_t i = 0; i < DEGREE_REFINEMENTS; ++i) {
                // The nodes are 0, 1, -1, 2, -2, ..., so the error is multiplied by about ((degree / 2)!)^2.
                const double nodeDigits = 2 * std::lgamma(degree / 2 + 1) * std::numbers::log10e;
                degree = std::max(1.0, std::ceil((requiredDigits + nodeDigits) / digitsPerDegree) + 1);
            }

            const bool useful = degree <= MAX_DEGREE && degree < static_cast<double>(prefix.length);
            return useful ? static_cast<uint32_t>(degree) : 0;
        }

        [[nodiscard]] static double calcLogMaxInput(const OrbitReturn &orbitReturn) {
            return orbitReturn.logZ * 2 + LOG_INPUT_MARGIN;
        }

        /** Makes the polynomials satisfy every jump of the orbit. */
        void requestMaps(LocatePlan &plan, const OrbitPlan &orbit, const double logOrbitGain) const {
            for (const PrefixJump &jump: orbit.jumps) {
                const OrbitReturn &orbitReturn =
                        *std::ranges::lower_bound(profile.getReturns(), jump.start, {}, &OrbitReturn::iteration);
                PrefixMapPlan &map = plan.maps[jump.mapIndex];

                map.nodeCount = std::max(map.nodeCount, jump.degree + 1);
                map.logMaxInput = std::max(map.logMaxInput, calcLogMaxInput(orbitReturn));
                map.logMinGain = std::min(map.logMinGain, logOrbitGain + orbitReturn.logNextGain);
            }
        }

        [[nodiscard]] double calcMapWork(const PrefixMapPlan &map) const {
            const double nodes = map.nodeCount;
            return map.orbit.work * std::ceil(nodes / threads) + nodes * nodes * INTERPOLATION_WORK;
        }
    };
} // namespace merutilm::rff2
