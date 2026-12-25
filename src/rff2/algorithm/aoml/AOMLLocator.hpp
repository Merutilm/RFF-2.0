//
// Created by Claude Opus 5.6 on 2026-12-26.
// The idea of reusing the beginning of the orbit is from AOML (github.com/superfractal/math).
//

#pragma once
#include <functional>
#include <memory>
#include <vector>

#include "../../app/FnListeners.hpp"
#include "../LocateHistory.hpp"
#include "../MB2LocateProgress.hpp"
#include "../MB2LocateResult.hpp"
#include "../Perturbator.h"
#include "PrefixMap.hpp"
#include "../RFFResult.hpp"

namespace merutilm::rff2 {

    /**
     * Finds the nucleus of the period of the reference, by reusing the beginning of the orbit.
     * It is faster than STMSLocator only if the orbit returns near the origin many times. See LOCATE_REUSE.md
     */
    class AOMLLocator {
        static constexpr double MIN_ADVANTAGE = 2;
        static constexpr double ESCAPE_RADIUS = 10;
        static constexpr double NUCLEUS_RADIUS = 0.2; // compared to the size of the Minibrot

        const ParallelRenderState &state;
        const ReferenceDataBase &reference;
        const uint32_t threads;
        const FnListeners::FnLocatingMB2W &fnLocatingMB2W;

        std::unique_ptr<OrbitProfile> profile;
        std::unique_ptr<PrefixPlanner> planner;
        MB2LocateProgress progress;
        LocateHistory history;

        int64_t exp10 = -1; // the precision of the current step
        fixed_point_complex c;
        fixed_point_complex z; // z_period, zero if c is the nucleus
        fixed_point_complex prevC;
        fixed_point_complex prevZ;
        fixed_point_complex dc; // from the current c to the next c

        double logDc = 0;
        double logZoom = 0; // log10 of the inverse of the Minibrot size
        std::vector<std::unique_ptr<PrefixMap>> maps; // same order as the plan, nullptr if it is not used

    public:
        /** The reference and the listener must be alive while it is used. */
        explicit AOMLLocator(const ParallelRenderState &state, const ReferenceDataBase &reference, uint32_t threads,
                               const FnListeners::FnLocatingMB2W &fnLocatingMB2W);

        /** Reads the reference, and returns whether it is much faster than STMSLocator. */
        [[nodiscard]] bool prepare();

        [[nodiscard]] RFFResult locate(MB2LocateResult &result);

    private:
        void initialize();

        [[nodiscard]] int64_t calcAimExp10() const;

        void setExp10(int64_t newExp10);

        /** Calculates z_period of the current c, and the size of the Minibrot. */
        [[nodiscard]] RFFResult solvePeriod();

        /**
         * If c is also the nucleus of a shorter period, the size of the Minibrot is defined by the shorter one.
         * @param cursor the end of the orbit
         */
        [[nodiscard]] double calcLogZoom(const OrbitPlan &plan, const OrbitCursor &cursor) const;

        [[nodiscard]] bool buildMap(const PrefixMapPlan &plan, std::unique_ptr<PrefixMap> &result);

        [[nodiscard]] bool processOrbit(const OrbitPlan &plan, OrbitCursor &cursor) const;

        [[nodiscard]] bool iterate(OrbitCursor &cursor, itt::ref count) const;

        /** Finds dc from the straight line passing through the last two results. Returns false if it is not a line. */
        [[nodiscard]] bool solveDc();
    };
} // namespace merutilm::rff2
