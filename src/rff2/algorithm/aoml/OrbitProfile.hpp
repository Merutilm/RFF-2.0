//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

#include "../../constants/FractalConstants.hpp"
#include "../../data/ReferenceData.hpp"
#include "../../parallel/ParallelRenderState.h"

namespace merutilm::rff2 {

    /** The orbit returned near the origin. After that, it is almost the same as the beginning of the orbit. */
    struct OrbitReturn {
        itt::ref iteration = 0;
        double logZ = 0; // log10|z|
        double logNextGain = 0; // log10|dz/dc|, at the next iteration
    };

    /** The beginning of the orbit, z_1 ~ z_length. It is the candidate to be reused. */
    struct OrbitPrefix {
        itt::ref length = 0;
        double logInverseRadius = 0; // log10(1 / r), P(u) converges if |u| < r
    };

    /**
     * Reads the reference once, and collects the values to decide where the beginning of the orbit can be reused.
     * Only the logarithms are used, so it is much faster than the calculation of the orbit.
     */
    class OrbitProfile {
        static constexpr double LOG_2 = std::numbers::log10e * std::numbers::ln2;
        static constexpr double INITIAL_MAX_LOG_Z = -1.5;
        static constexpr double MAX_LOG_Z_DECREMENT = 0.5;
        static constexpr size_t MAX_RETURNS = 1 << 18;

        itt::ref period = 0;
        std::vector<OrbitReturn> returns;
        std::vector<OrbitPrefix> prefixes;

        double maxLogZ = INITIAL_MAX_LOG_Z; // it is not a return if z is larger than this
        double minLogZ = 0;
        double logGain = 0;
        double logInverseRadius = 0;

    public:
        /** It is incomplete if the state is interrupted. */
        explicit OrbitProfile(const ParallelRenderState &state, const HNREDataBase &reference) :
            period(reference.longestPeriod()) {

            reference.visitOrbit([this, &state](const itt::ref iteration, const complex<dex> &z) {
                addIteration(iteration, z);
                return iteration % Constants::Fractal::HOTPATH_INTERRUPT_CHECK_INTERVAL != 0 ||
                       !state.interruptRequested();
            });
        }

        [[nodiscard]] itt::ref getPeriod() const { return period; }

        /** In the order of iterations. */
        [[nodiscard]] const std::vector<OrbitReturn> &getReturns() const { return returns; }

        /** From the shortest one. */
        [[nodiscard]] const std::vector<OrbitPrefix> &getPrefixes() const { return prefixes; }

    private:
        void addIteration(const itt::ref iteration, const complex<dex> &z) {
            const double logZ = rff_math::log10(z.norm_sqr_dex()) / 2;
            const double logNextGain = logGain + logZ + LOG_2; // dz' = 2z * dz

            // The next orbit is the closest one to the beginning.
            if (iteration == 1) {
                minLogZ = logZ;
            } else if (logZ < minLogZ) {
                minLogZ = logZ;
                prefixes.emplace_back(iteration, logInverseRadius);
            }

            if (logZ < maxLogZ)
                addReturn({iteration, logZ, logNextGain});

            // If dz is larger than z, the orbit of (c + u) is not similar to the orbit of c anymore.
            logInverseRadius = std::max(logInverseRadius, logGain - logZ);
            logGain = logNextGain;
        }

        void addReturn(const OrbitReturn &orbitReturn) {
            returns.push_back(orbitReturn);

            // The shallow returns save only a few iterations, so they are discarded first.
            while (returns.size() > MAX_RETURNS) {
                maxLogZ -= MAX_LOG_Z_DECREMENT;
                std::erase_if(returns, [this](const OrbitReturn &r) { return r.logZ >= maxLogZ; });
            }
        }
    };
} // namespace merutilm::rff2
