//
// Created by Claude Opus 5.6 on 2026-12-26.
// The idea of reusing the beginning of the orbit is from AOML (github.com/superfractal/math).
//

#include "AOMLLocator.hpp"

#include <atomic>

#include "../../parallel/ParallelRange.hpp"

namespace merutilm::rff2 {

    AOMLLocator::AOMLLocator(const ParallelRenderState &state, const ReferenceDataBase &reference,
                                 const uint32_t threads, const FnListeners::FnLocatingMB2W &fnLocatingMB2W) :
        state(state), reference(reference), threads(threads), fnLocatingMB2W(fnLocatingMB2W), progress(reference) {}

    bool AOMLLocator::prepare() {
        // The captured period is already processed as a single step, there is almost nothing to reuse.
        if (reference.segmentCount() != 1)
            return false;

        initialize();
        profile = std::make_unique<OrbitProfile>(state, reference.segmentData(0));
        if (state.interruptRequested())
            return false;

        const auto digits = static_cast<double>(-calcAimExp10());
        planner = std::make_unique<PrefixPlanner>(*profile, threads);
        planner->selectPrefixes(digits);

        // STMSLocator calculates both an and bn, but every iteration is divided into the threads.
        const double directWork = static_cast<double>(profile->getPeriod()) * 2 / threads;
        return planner->createPlan(digits).work * MIN_ADVANTAGE < directWork;
    }

    void AOMLLocator::initialize() {
        const HNRERowData &row = reference.hnreHighestData();
        prevC = row.inputC;
        prevZ = reference.segmentData(0).checkpoints.back().z;

        // The first step uses the derivative of the reference.
        dc = row.mbNucleusOff;
        dc.set_exp10(Perturbator::logZoomToExp10(reference.generalSettings.logZoom));
        c = prevC;
        c.set_exp10(Perturbator::logZoomToExp10(reference.generalSettings.logZoom));
        fixed_point_complex::add(c, c, dc);

        logDc = rff_math::log10(static_cast<complex<dex>>(dc).max());
        logZoom = rff_math::log10(row.dcTransform.norm());
    }

    int64_t AOMLLocator::calcAimExp10() const {
        return Perturbator::logZoomToExp10(logZoom + MB2LocateResult::LOG_ZOOM_OFFSET);
    }

    void AOMLLocator::setExp10(const int64_t newExp10) {
        exp10 = newExp10;
        for (fixed_point_complex *const value: {&c, &z, &prevC, &prevZ, &dc}) {
            value->set_exp10(exp10);
        }
    }

    RFFResult AOMLLocator::locate(MB2LocateResult &result) {
        history = {.dcExp10 = static_cast<int64_t>(logDc)};
        dex error = dex::ZERO;

        // z is calculated before c is moved, so it is repeated until c moves less than a pixel of the result.
        do {
            if (!history.update(static_cast<int64_t>(logDc), error))
                return RFFResults::ERROR_LOCATOR_NUCLEUS_NOT_FOUND;

            setExp10(history.calcStepExp10(calcAimExp10()));
            progress.startStep();

            if (const RFFResult r = solvePeriod(); r != RFFResults::SUCCESS)
                return r;
            if (!solveDc())
                return RFFResults::ERROR_LOCATOR_ALREADY_NUCLEUS;

            prevC = c;
            prevZ = z;
            fixed_point_complex::add(c, c, dc);

            // zero means that it is smaller than the last digit
            logDc = dc.is_zero() ? static_cast<double>(exp10)
                                 : rff_math::log10(static_cast<complex<dex>>(dc).max());
            error = static_cast<complex<dex>>(z).max();
            progress.finishStep(logZoom, logDc);

        } while (logDc > -logZoom - MB2LocateResult::LOG_ZOOM_OFFSET);

        result = {.center = c, .logZoom = logZoom + MB2LocateResult::LOG_ZOOM_OFFSET};
        return RFFResults::SUCCESS;
    }

    RFFResult AOMLLocator::solvePeriod() {
        const LocatePlan plan = planner->createPlan(static_cast<double>(-exp10));
        const auto tasks = static_cast<uint32_t>(plan.maps.size() + 1);
        bool success = true;

        // The shorter ones are used to create the longer ones.
        maps.clear();
        for (const PrefixMapPlan &mapPlan: plan.maps) {
            fnLocatingMB2W(progress.update(static_cast<uint32_t>(maps.size()), tasks));
            success = success && buildMap(mapPlan, maps.emplace_back());
        }
        fnLocatingMB2W(progress.update(tasks - 1, tasks));

        OrbitCursor cursor(c, exp10);
        success = success && processOrbit(plan.orbit, cursor);
        if (state.interruptRequested())
            return RFFResults::CANCELLED;
        if (!success)
            return RFFResults::ERROR_LOCATOR_Z_ESCAPED;

        logZoom = calcLogZoom(plan.orbit, cursor);
        z = std::move(cursor.z);
        return RFFResults::SUCCESS;
    }

    double AOMLLocator::calcLogZoom(const OrbitPlan &plan, const OrbitCursor &cursor) const {
        for (const OrbitPrefix &prefix: profile->getPrefixes()) {
            if (plan.length % prefix.length == 0) {
                OrbitCursor shorter(c, exp10);
                const bool success = processOrbit(plan.cut(prefix.length), shorter);

                // (distance to the nucleus) / size = |z / bn| * |an * bn|
                const auto z0 = static_cast<complex<dex>>(shorter.z);
                if (success && (z0 * shorter.an).try_normalized_value().norm() < dex(NUCLEUS_RADIUS))
                    return rff_math::log10((shorter.an * shorter.bn).try_normalized_value().norm());
            }
        }
        return rff_math::log10((cursor.an * cursor.bn).try_normalized_value().norm());
    }

    bool AOMLLocator::buildMap(const PrefixMapPlan &plan, std::unique_ptr<PrefixMap> &result) {
        if (plan.nodeCount == 0)
            return true;

        PrefixMap map(plan, exp10);
        std::atomic success = true;

        const auto calcNodes = [this, &plan, &map, &success](const size_t begin, const size_t end) {
            for (size_t i = begin; i < end; ++i) {
                OrbitCursor cursor(map.createNodeInput(i), exp10);
                fixed_point_complex::add(cursor.z, cursor.z, c);

                if (!processOrbit(plan.orbit, cursor))
                    success = false;
                map.setNodeResult(i, std::move(cursor));
            }
        };
        ParallelRange::dispatch(map.getNodeCount(), calcNodes, threads);

        if (success)
            map.interpolate();
        result = std::make_unique<PrefixMap>(std::move(map));
        return success;
    }

    bool AOMLLocator::processOrbit(const OrbitPlan &plan, OrbitCursor &cursor) const {
        itt::ref iteration = 1;

        for (const PrefixJump &jump: plan.jumps) {
            if (!iterate(cursor, jump.start - iteration) || !maps[jump.mapIndex]->jump(cursor, jump.degree))
                return false;
            iteration = jump.start + jump.length;
        }
        return iterate(cursor, plan.length - iteration);
    }

    bool AOMLLocator::iterate(OrbitCursor &cursor, const itt::ref count) const {
        for (itt::ref i = 0; i < count; ++i) {
            if (i % Constants::Fractal::HOTPATH_INTERRUPT_CHECK_INTERVAL == 0 && state.interruptRequested())
                return false;

            const auto z0 = static_cast<complex<dex>>(cursor.z);
            if (z0.max() > dex(ESCAPE_RADIUS))
                return false;

            cursor.multiplyDerivatives(z0 * dex(2), complex<dex>::ONE);
            fixed_point_complex::sqr(cursor.z, cursor.z, cursor.temps);
            fixed_point_complex::add(cursor.z, cursor.z, c);
        }
        return true;
    }

    bool AOMLLocator::solveDc() {
        // dc = -z * (c - prevC) / (z - prevZ)
        fixed_point_complex deltaC(0.0, 0.0, exp10);
        fixed_point_complex deltaZ(0.0, 0.0, exp10);
        fixed_point_complex::sub(deltaC, c, prevC);
        fixed_point_complex::sub(deltaZ, z, prevZ);
        if (deltaC.is_zero() || deltaZ.is_zero())
            return false;

        // The division squares the denominator, so its digits are lost if it is too small. Makes it close to 1 first.
        auto temps = fixed_point_util::create_temps(exp10);
        const fixed_point_complex scale(dex::ONE / static_cast<complex<dex>>(deltaZ).max(), dex::ZERO, exp10);
        fixed_point_complex::mul(deltaZ, deltaZ, scale, temps);
        fixed_point_complex::mul(dc, z, scale, temps);
        fixed_point_complex::div(dc, dc, deltaZ, temps);

        fixed_point_complex::mul(dc, dc, deltaC, temps);
        dc.neg();
        return true;
    }
} // namespace merutilm::rff2
