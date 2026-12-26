//
// Created by Merutilm on 2025-05-18.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <optional>

#include "../parallel/ParallelRenderState.h"
#include "../settings/FrtGeneralSettings.hpp"
#include "../settings/FrtHNRESettings.hpp"
#include "../settings/FrtPerturbationSettings.hpp"
#include "HNREMPAView.hpp"
#include "HNREReferenceView.hpp"
#include "IterationView.hpp"
#include "MB2MPAGenerator.hpp"
#include "Perturbator.h"

namespace merutilm::rff2 {


    struct MB2PerturbatorBase : Perturbator {

        ParallelRenderState &state;
        complex<dex> off = complex<dex>::ZERO;

        // HNRE loop
        complex<dex> loopScale = complex<dex>::ONE; // pixel -> the highest level
        std::vector<complex<dex>> loopOffs; // the center of the view in each level, empty if the rows are not repeated

        const FrtGeneralSettings &generalSettings;
        const FrtPerturbationSettings &ptbSettings;
        const FrtHNRESettings &hnreSettings;
        const dex maxIteration = rff_math::exp10(ptbSettings.logMaxIteration);
        const itt::ptb maxIteration0 = static_cast<itt::ptb>(maxIteration);
        const float interiorDetectRadius =
                ptbSettings.interiorDetectRadiusPower == 0 ? 0 : pow(10, -ptbSettings.interiorDetectRadiusPower);
        const double bailout2 = generalSettings.bailout * generalSettings.bailout;
        const double hnreRadiusThreshold = std::pow(10, -hnreSettings.hnreRadiusThresholdPower);

        MB2PerturbatorBase(ParallelRenderState &state, const FrtGeneralSettings &generalSettings,
                           const FrtPerturbationSettings &ptbSettings, const FrtHNRESettings &hnreSettings) :
            state(state), generalSettings(generalSettings), ptbSettings(ptbSettings), hnreSettings(hnreSettings) {}
    };

    template<Number Num>
    struct HNREDerivativeCandidate {
        complex<Num> z;
        itt::ptb iteration;
    };

    enum class HNREIterateResult : uint8_t {
        /** escaped or reached to the maximum iteration */
        FINISHED,
        /** dz is replaced to z, a new reference must be selected */
        REBASED,
        /** all steps of the chain are used, dz is not changed */
        CHAIN_END,
        /** dz is replaced to z, it is too large to be processed in the current level */
        LEVEL_LEFT
    };

    template<Number Num>
    struct HNREPixelState {
        static constexpr uint32_t PERIODIC_POINT_HISTORY_LENGTH = 8;

        complex<Num> dz = complex<Num>::ZERO;
        itt::ptb absIteration = 0;
        bool maxReached = false;
        double currDistance2 = 0;
        double prevDistance2 = 0;
        std::array<complex<Num>, PERIODIC_POINT_HISTORY_LENGTH> pdz = {};
        uint32_t pdzIndex = 0;
        size_t pdzLevel = 0;

        /** The history of the other level has a different coordinate. */
        void resetHistoryIfLevelChanged(const size_t level) {
            if (pdzLevel == level)
                return;
            pdz.fill(complex<Num>::ZERO);
            pdzIndex = 0;
            pdzLevel = level;
        }
    };

    template<Number Num>
    struct MB2Perturbator final : MB2PerturbatorBase {
        using numtype = Num;

        const ReferenceData<Num> &reference;
        const MPAData<Num> &mpa;
        /** The index of the chain which starts each level. The same chains can be repeated in the loop. */
        const std::vector<size_t> &hnreFirstReferenceChainIndices;
        const HNREPeriodMat &periodMat;
        const bool levelCanGoUp = hnreSettings.hnreInterferenceTolerancePower > 0;
        /** z is processed in the lower level if |z|^2 is not smaller than this. */
        std::vector<double> levelRadius2;
        std::vector<itt::ptb> levelMaxIterations;
        /** The entire period of each level, one step of the next level. */
        std::vector<dex> levelPeriods;
        std::vector<dex> levelDcMax;

        explicit MB2Perturbator(ParallelRenderState &state, const FrtGeneralSettings &generalSettings,
                                const FrtPerturbationSettings &ptbSettings, const FrtHNRESettings &hnreSettings,
                                const ReferenceData<Num> &reference, const MPAData<Num> &table,
                                const std::vector<size_t> &firstLevelChainIndices, const HNREPeriodMat &periodMat) :
            MB2PerturbatorBase(state, generalSettings, ptbSettings, hnreSettings), reference(reference), mpa(table),
            hnreFirstReferenceChainIndices(firstLevelChainIndices), periodMat(periodMat) {
            initLevels();
        }

        ~MB2Perturbator() override = default;

        void compute(IterationView &itView, const complex<Num> &dc) const noexcept;

        /** The chain which starts the level, it has the transform to the next level. */
        [[nodiscard]] const HNREReferenceChain<Num> &levelChain(const size_t i) const {
            return reference.hnreReferenceChains[hnreFirstReferenceChainIndices[i]];
        }

        /** The highest level of the loop uses the table adjusted to the view, the others use that of the minibrot. */
        [[nodiscard]] const HNREMPAData<Num> &mpaData(const size_t chainIndex, const size_t level) const {
            const bool looped = !mpa.loopedHNREList.empty() && level + 1 == hnreFirstReferenceChainIndices.size();
            return looped ? mpa.loopedHNREList[chainIndex] : mpa.originalHNREList[chainIndex];
        }

        /** The iterations of a single step of the level. */
        [[nodiscard]] dex stepPeriod(const size_t level) const {
            return level == 0 ? periodMat.getUnit() : levelPeriods[level - 1];
        }

    private:
        void initLevels();

        [[nodiscard]] itt::ptb remainedIteration(const dex iteration) const {
            const dex remained = maxIteration - iteration;
            return remained >= dex(static_cast<double>(itt::PTB_MAX >> 1)) ? itt::PTB_MAX >> 1
                                                                          : static_cast<itt::ptb>(remained);
        }

        /**
         * Every point of the real axis between -2 and 0.25 is in the Mandelbrot set, so no iterations are required.
         * Same as is_inside_real_axis() of the shader.
         * @param dc dc of the lowest level
         */
        [[nodiscard]] bool isInsideRealAxis(const complex<Num> &dc) const;

        [[nodiscard]] bool checkInteriorBasic(const complex<Num> &c) const;

        bool checkInteriorAndApply(HNREPixelState<Num> &pixel, const complex<Num> &dz, Num dcMax) const;

        void applyMPApproximation(HNREReferenceView<Num> &referenceView, HNREMPAView<Num> &mpaView, complex<Num> &dz,
                                  const complex<Num> &dc, itt::ptb &iteration, itt::ref &refIteration,
                                  itt::ref maxSkip) const;

        /** |z|^2, but it is limited to the square of HNRE_MAX_DISTANCE. */
        [[nodiscard]] static double calcLimitedDistance2(const complex<Num> &z);

        /** @tparam LIMITED z can be too large to be squared, it is required if the reference has several levels */
        template<bool LIMITED>
        static void updateDistance(const complex<Num> &z, double &prevDistance2, double &currDistance2);

        static bool tryRebase(HNREReferenceView<Num> &view, const complex<Num> &z, complex<Num> &dz,
                              itt::ref &refIteration, itt::ref maxRefIteration);


        static void perturbationStep(HNREReferenceView<Num> &view, complex<Num> &dz, const complex<Num> &dc,
                                     itt::ptb &iteration, itt::ref &refIteration);

        [[nodiscard]] bool isInsideLevel(const complex<Num> &z, const size_t level) const {
            return calcLimitedDistance2(z) < levelRadius2[level];
        }

        /**
         * If dz is much smaller than z, the pixel must follow the reference because replacing dz to z loses the digits.
         * It is safe because z is almost same as the reference, which is already verified.
         */
        [[nodiscard]] static bool canReplaceReference(const complex<Num> &z, const complex<Num> &dz) {
            return z.max() <= dz.max() * Num(2);
        }

        void selectLevel(complex<Num> &z, size_t &level, bool allowLevelUp) const;

        void moveToNextChain(complex<Num> &dz, size_t &chainIndex, size_t &level) const;

        /** Moves dc from a level to another level, it is only multiplied by dcTransform or the reciprocal of it. */
        [[nodiscard]] complex<Num> applyDcTransform(complex<Num> dc, size_t from, size_t to) const;

        /** dc of the level is relative to the center of the loop, so the center of the view must be added. */
        [[nodiscard]] complex<Num> addLoopOff(const complex<Num> &dc, const size_t level) const {
            return loopOffs.empty() ? dc : (dc + static_cast<complex<Num>>(loopOffs[level])).try_normalized_value();
        }

        void computeIterationInternal(IterationView &itView, const complex<Num> &dc) const noexcept;

        void hnreComputeIterationInternal(IterationView &itView, const complex<Num> &dc) const noexcept;

        /**
         * @tparam SINGLE_CHAIN the reference has only one chain. the level is never changed,
         * so all the level tests are removed from the hot loop. (inlining)
         */
        template<bool SINGLE_CHAIN>
        [[nodiscard]] HNREIterateResult hnreIterate(HNREPixelState<Num> &pixel, size_t chainIndex, size_t level,
                                                    const complex<Num> &dc, itt::ptb &intIter, double &decIter,
                                                    itt::ptb maxIter,
                                                    HNREDerivativeCandidate<Num> *candidate) const noexcept;
    };

    template<Number Num>
    void MB2Perturbator<Num>::initLevels() {
        const dex tolerance = levelCanGoUp
                                      ? rff_math::exp10(-static_cast<double>(hnreSettings.hnreInterferenceTolerancePower))
                                      : dex::ZERO;

        levelRadius2.assign(hnreFirstReferenceChainIndices.size(), DBL_MAX);
        levelMaxIterations.assign(hnreFirstReferenceChainIndices.size(), 0);
        for (size_t i = 0; i < hnreFirstReferenceChainIndices.size(); ++i) {
            for (size_t j = i; j < hnreFirstReferenceChainIndices.size(); ++j) {
                levelMaxIterations[i] = std::max(levelMaxIterations[i], periodMat.getLevelPeriod(j)[i]);
            }
            levelMaxIterations[i] *= hnreSettings.hnreMaxIterationMultiplier;
            levelPeriods.push_back(levelChain(i).mergedPeriod);
            levelDcMax.push_back(levelChain(i).levelDcMax);

            if (i > 0 && levelCanGoUp && !levelChain(i - 1).interferenceRatio.is_zero())
                levelRadius2[i] = static_cast<double>(std::min(tolerance / levelChain(i - 1).interferenceRatio,
                                                               dex(Constants::Fractal::HNRE_MAX_LEVEL_RADIUS2)));
        }
    }

    template<Number Num>
    void MB2Perturbator<Num>::compute(IterationView &itView, const complex<Num> &dc) const noexcept {
        // the modular values are generated at PixelIterationBuffer::publish()
        if (hnreFirstReferenceChainIndices.size() == 1 && loopOffs.empty()) {
            computeIterationInternal(itView, dc);
        } else {
            hnreComputeIterationInternal(itView, dc);
        }
    }

    template<Number Num>
    bool MB2Perturbator<Num>::isInsideRealAxis(const complex<Num> &dc) const {
        // the first chain always starts from the lowest level, so its z_1 is c
        const complex<Num> c = levelChain(0).getCompressedArray()[1] + dc;

        // -2 and 0.25 are excluded, because the values outside of the set can be rounded to them
        return rff_math::is_zero(c.im) && c.re > Num(-2) && c.re < Num(0.25);
    }

    template<Number Num>
    bool MB2Perturbator<Num>::checkInteriorBasic(const complex<Num> &c) const {
        const auto cr = static_cast<double>(c.re);
        const auto ci = static_cast<double>(c.im);

        // fast calculation of main bulb
        const auto crm025 = cr - 0.25;
        const auto crm025rs = crm025 * crm025 + ci * ci;
        if (crm025rs < 0.5 * (std::sqrt(crm025rs) - crm025))
            return true;

        if (const auto crp100 = cr + 1; crp100 * crp100 + ci * ci < 0.0625)
            return true;


        return false;
    }
    template<Number Num>
    bool MB2Perturbator<Num>::checkInteriorAndApply(HNREPixelState<Num> &pixel, const complex<Num> &dz,
                                                    const Num dcMax) const {
        if (interiorDetectRadius == 0)
            return false;

        for (const complex<Num> &pdz0: pixel.pdz) {
            Num rad = (pdz0 - dz).max();
            if (rad * rad < interiorDetectRadius * dcMax) {
                return true;
            }
        }

        pixel.pdz[pixel.pdzIndex++] = dz;
        if (pixel.pdzIndex == pixel.pdz.size())
            pixel.pdzIndex = 0;

        return false;
    }
    template<Number Num>
    void MB2Perturbator<Num>::applyMPApproximation(HNREReferenceView<Num> &referenceView, HNREMPAView<Num> &mpaView,
                                                   complex<Num> &dz, const complex<Num> &dc, itt::ptb &iteration,
                                                   itt::ref &refIteration, const itt::ref maxSkip) const {
        if (const PA<Num> *paPtr = mpaView.lookup(referenceView, refIteration, dz, maxSkip); paPtr != nullptr) {
            const PA<Num> &pa = *paPtr;

            dz = pa.apply(dz, dc);
            iteration += pa.skip;
            refIteration += pa.skip;
        }
    }


    template<Number Num>
    double MB2Perturbator<Num>::calcLimitedDistance2(const complex<Num> &z) {
        constexpr double MAX_DISTANCE = Constants::Fractal::HNRE_MAX_DISTANCE;
        // the test must be done before the conversion, because infinity is unavailable with -ffast-math
        if constexpr (!std::is_same_v<Num, float>) {
            if (z.max() >= Num(MAX_DISTANCE))
                return MAX_DISTANCE * MAX_DISTANCE;
        }
        return static_cast<complex<double>>(z).norm_sqr();
    }

    template<Number Num>
    template<bool LIMITED>
    void MB2Perturbator<Num>::updateDistance(const complex<Num> &z, double &prevDistance2, double &currDistance2) {
        prevDistance2 = currDistance2;
        currDistance2 = LIMITED ? calcLimitedDistance2(z) : static_cast<complex<double>>(z).norm_sqr();
    }


    template<Number Num>
    bool MB2Perturbator<Num>::tryRebase(HNREReferenceView<Num> &view, const complex<Num> &z, complex<Num> &dz,
                                        itt::ref &refIteration, const itt::ref maxRefIteration) {
        if (refIteration == maxRefIteration || z.max() < dz.max()) {
            view.reset();
            refIteration = 0;
            dz = z;
            return true;
        }
        return false;
    }


    template<Number Num>
    void MB2Perturbator<Num>::perturbationStep(HNREReferenceView<Num> &view, complex<Num> &dz, const complex<Num> &dc,
                                               itt::ptb &iteration, itt::ref &refIteration) {
        dz = (view.get() * 2 + dz) * dz + dc;
        view.next();

        ++iteration;
        ++refIteration;
    }


    template<Number Num>
    void MB2Perturbator<Num>::selectLevel(complex<Num> &z, size_t &level, const bool allowLevelUp) const {
        bool levelUp = allowLevelUp;
        while (levelUp && level + 1 < hnreFirstReferenceChainIndices.size()) {
            const complex<Num> next =
                    (z * static_cast<complex<Num>>(levelChain(level).dzTransform)).try_normalized_value();
            levelUp = isInsideLevel(next, level + 1);
            if (levelUp) {
                z = next;
                ++level;
            }
        }
        while (level > 0 && !isInsideLevel(z, level)) {
            --level;
            z = (z / static_cast<complex<Num>>(levelChain(level).dzTransform)).try_normalized_value();
        }
    }

    template<Number Num>
    void MB2Perturbator<Num>::moveToNextChain(complex<Num> &dz, size_t &chainIndex, size_t &level) const {
        const HNREReferenceChain<Num> &chain = reference.hnreReferenceChains[chainIndex];
        // the same row can be repeated in the higher levels, so only the difference of the level is used
        const size_t nextLevel = level + reference.hnreReferenceChains[chainIndex + 1].levelCol - chain.levelCol;
        complex<Num> z = chain.lastZ + dz;

        for (; level < nextLevel; ++level) {
            const auto transform = static_cast<complex<Num>>(levelChain(level).dzTransform);
            dz = (dz * transform).try_normalized_value();
            z = (z * transform).try_normalized_value();
        }
        for (; level > nextLevel; --level) {
            const auto transform = static_cast<complex<Num>>(levelChain(level - 1).dzTransform);
            dz = (dz / transform).try_normalized_value();
            z = (z / transform).try_normalized_value();
        }

        if (isInsideLevel(z, level) || !canReplaceReference(z, dz)) {
            ++chainIndex;
            assert(reference.hnreReferenceChains[chainIndex].levelRow == chain.levelRow);
        } else {
            // the reference can be processed in this level, but the pixel cannot
            selectLevel(z, level, false);
            dz = z;
            chainIndex = hnreFirstReferenceChainIndices[level];
        }
    }

    template<Number Num>
    complex<Num> MB2Perturbator<Num>::applyDcTransform(complex<Num> dc, size_t from, const size_t to) const {
        for (; from < to; ++from) {
            dc = (dc * static_cast<complex<Num>>(levelChain(from).dcTransform)).try_normalized_value();
        }
        for (; from > to; --from) {
            const complex<dex> inverseDcTransform = complex<dex>::ONE / levelChain(from - 1).dcTransform;
            dc = (dc * static_cast<complex<Num>>(inverseDcTransform)).try_normalized_value();
        }
        return dc;
    }

    template<Number Num>
    void MB2Perturbator<Num>::computeIterationInternal(IterationView &itView, const complex<Num> &dc) const noexcept {


        itt::ptb intIter = 0;
        double decIter = 0;
        HNREPixelState<Num> pixel;

        const complex<Num> pixelDc = dc + static_cast<complex<Num>>(off);
        pixel.maxReached = isInsideRealAxis(pixelDc);

        // the reference has only one chain, so the result is always FINISHED
        if (!pixel.maxReached)
            (void) hnreIterate<true>(pixel, 0, 0, pixelDc, intIter, decIter, maxIteration0, nullptr);

        double logIt;
        if (ptbSettings.absoluteIterationMode) {
            const itt::ptb absIter = std::max(pixel.absIteration, static_cast<itt::ptb>(1));
            logIt = rff_math::log10(static_cast<double>(absIter));
            itView.iterationsArray[0] = absIter;
            *itView.decIteration = 0;
        } else {
            logIt = pixel.maxReached ? ptbSettings.logMaxIteration : rff_math::log10(intIter + decIter);
            itView.iterationsArray[0] = pixel.maxReached ? itt::PTB_MAX : intIter;
            *itView.decIteration = decIter;
        }

        *itView.logIteration = logIt;
    }


    template<Number Num>
    void MB2Perturbator<Num>::hnreComputeIterationInternal(IterationView &itView,
                                                           const complex<Num> &dc) const noexcept {
        const bool loop = !loopOffs.empty();
        const size_t highestLevel = hnreFirstReferenceChainIndices.size() - 1;

        // in the loop, dc is already moved to the highest level
        const complex<Num> startDc = loop ? dc : dc + static_cast<complex<Num>>(off);
        const size_t startLevel = loop ? highestLevel : 0;
        complex<Num> levelDc = applyDcTransform(startDc, startLevel, highestLevel);

        // iterations of each level when the higher level was used last
        std::vector<itt::ptb> baseIterations(hnreFirstReferenceChainIndices.size(), 0);
        std::ranges::fill(itView.iterationsArray, 0);

        HNREPixelState<Num> pixel;
        HNREDerivativeCandidate<Num> candidate;
        dex iteration(0);
        size_t level = highestLevel;
        size_t chainIndex = hnreFirstReferenceChainIndices[level];
        pixel.pdzLevel = level;
        // dc of the lowest level of the loop can be rounded to zero, so the pixel must be real at the highest level too
        pixel.maxReached = (!loop || rff_math::is_zero(startDc.im)) &&
                           isInsideRealAxis(addLoopOff(applyDcTransform(startDc, startLevel, 0), 0));
        bool finished = pixel.maxReached;

        while (!finished) {
            itt::ptb &levelIteration = itView.iterationsArray[level];
            const itt::ptb prevIteration = levelIteration;
            const itt::ptb levelMaxIteration = level == 0
                                                       ? prevIteration + remainedIteration(iteration)
                                                       : baseIterations[level] + levelMaxIterations[level];
            const bool canEscape = level == 0 || levelCanGoUp;
            const HNREIterateResult result =
                    hnreIterate<false>(pixel, chainIndex, level, addLoopOff(levelDc, level), levelIteration,
                                       *itView.decIteration, levelMaxIteration, canEscape ? nullptr : &candidate);

            iteration += dex(levelIteration - prevIteration) * stepPeriod(level);
            iteration.try_normalize();

            const size_t prevLevel = level;
            switch (result) {
                using enum HNREIterateResult;
                case FINISHED:
                    finished = level == 0 || pixel.maxReached || state.interruptRequested();
                    if (!finished) {
                        // HNRE-Special : z is the last point which is close to the origin
                        --level;
                        pixel.dz /= static_cast<complex<Num>>(levelChain(level).dzTransform);
                        chainIndex = hnreFirstReferenceChainIndices[level];
                    }
                    break;
                case CHAIN_END:
                    moveToNextChain(pixel.dz, chainIndex, level);
                    break;
                case REBASED:
                case LEVEL_LEFT:
                    if (levelCanGoUp)
                        selectLevel(pixel.dz, level, result == REBASED);
                    chainIndex = hnreFirstReferenceChainIndices[level];
                    break;
            }

            if (level != prevLevel) {
                // the lower levels of the loop can be too small for the type, so dc starts again from the highest level
                levelDc = loop && level > prevLevel ? applyDcTransform(startDc, highestLevel, level)
                                                    : applyDcTransform(levelDc, prevLevel, level);
                pixel.currDistance2 = calcLimitedDistance2(reference.hnreReferenceChains[chainIndex].getCompressedArray().front() + pixel.dz);
                std::ranges::copy(itView.iterationsArray.first(level), baseIterations.begin());
            }
            if (result != HNREIterateResult::CHAIN_END && !finished) {
                pixel.resetHistoryIfLevelChanged(level);
                if (result == HNREIterateResult::REBASED &&
                    checkInteriorAndApply(pixel, pixel.dz, static_cast<Num>(levelDcMax[level])))
                    pixel.maxReached = true;
            }
            if (iteration >= maxIteration && !finished)
                pixel.maxReached = true;
            finished |= pixel.maxReached;
        }

        if (ptbSettings.absoluteIterationMode) {
            // the actual loop count has no relation to the period of each level
            const itt::ptb absIter = std::max(pixel.absIteration, static_cast<itt::ptb>(1));
            std::ranges::fill(itView.iterationsArray, 0);
            itView.iterationsArray[0] = absIter;
            *itView.decIteration = 0;
            *itView.logIteration = rff_math::log10(static_cast<double>(absIter));
        } else {
            if (pixel.maxReached)
                itView.iterationsArray[0] = itt::PTB_MAX;
            *itView.logIteration =
                    pixel.maxReached ? ptbSettings.logMaxIteration : rff_math::log10(iteration + *itView.decIteration);
        }
    }


    template<Number Num>
    template<bool SINGLE_CHAIN>
    HNREIterateResult
    MB2Perturbator<Num>::hnreIterate(HNREPixelState<Num> &pixel, const size_t chainIndex, const size_t level,
                                     const complex<Num> &dc, itt::ptb &intIter, double &decIter,
                                     const itt::ptb maxIter,
                                     HNREDerivativeCandidate<Num> *candidate) const noexcept {
        if (state.interruptRequested())
            return HNREIterateResult::FINISHED;

        // local copies of the hot values, stored to the pixel only when the loop ends
        complex<Num> dz = pixel.dz;
        itt::ptb iteration = intIter;
        itt::ptb absIteration = pixel.absIteration;
        double currDistance2 = pixel.currDistance2;
        double prevDistance2 = pixel.prevDistance2;
        const auto finish = [&](const HNREIterateResult result) {
            // it is squared at the next step, so the mantissa becomes zero if it is rebased many times without this
            pixel.dz = dz.try_normalized_value();
            pixel.absIteration = absIteration;
            pixel.currDistance2 = currDistance2;
            pixel.prevDistance2 = prevDistance2;
            intIter = iteration;
            return result;
        };

        // field reference
        if (candidate) {
            candidate->z = dz;
            candidate->iteration = iteration;
        }

        const HNREMPAData<Num> &data = mpaData(chainIndex, level);
        const size_t levelRow = data.hnreTarget->levelRow;
        const itt::ref maxRefIteration = data.hnreTarget->longestPeriod();
        const Num dcMax = static_cast<Num>(levelDcMax[level]);
        const double radius2 = levelRadius2[level];
        const double escapeRadius2 = !SINGLE_CHAIN && level > 0 && levelCanGoUp ? DBL_MAX : bailout2;

        // the next reference after rebasing is always same as the current reference
        const bool hasNextChain = chainIndex + 1 < reference.levelRowEndChainIndices(levelRow);
        const bool rebaseInPlace = SINGLE_CHAIN || (chainIndex == reference.levelRowStartChainIndices[levelRow] && !hasNextChain &&
                                                    (!levelCanGoUp || level == hnreFirstReferenceChainIndices.size() - 1));

        HNREReferenceView<Num> referenceView = data.hnreTarget->makeReferenceView();
        std::optional<HNREMPAView<Num>> mpaView;
        if (data.pool)
            mpaView.emplace(data.makeMPAView());

        // basic interior detection

        // referenceView.next();
        // if (checkInteriorBasic(referenceView.get() + dc)) {
        //     accIteration = maxIteration;
        //     return;
        // }
        // referenceView.reset();

        // generate initial iteration and dz
        itt::ref refIteration = 0;

        // HNRE-Special : the point to roll back can be skipped by MPA.
        // In this case, iterate again from the last rebased point, with shorter skips as it gets closer to the end.
        complex<Num> rebasedDz = dz;
        itt::ptb rebasedIteration = iteration;
        itt::ref searchEnd = 0; // 0 : not searching

        // start!!
        for (; currDistance2 <= escapeRadius2 && iteration < maxIter; ++absIteration) {

            assert(refIteration < maxRefIteration);
            perturbationStep(referenceView, dz, dc, iteration, refIteration);

            const complex<Num> z = referenceView.get() + dz;
            updateDistance<!SINGLE_CHAIN>(z, prevDistance2, currDistance2);

            if (!SINGLE_CHAIN && candidate && mpaView && searchEnd == 0 && currDistance2 > escapeRadius2 &&
                iteration > candidate->iteration + Constants::Fractal::HNRE_MAX_ROLLBACK_ITERATION) {
                searchEnd = refIteration;
                dz = rebasedDz;
                iteration = rebasedIteration;
                refIteration = 0;
                currDistance2 = 0;
                referenceView.reset();
                mpaView->reset();
                continue;
            }

            if (!SINGLE_CHAIN && currDistance2 >= radius2 && canReplaceReference(z, dz)) {
                dz = z;
                return finish(HNREIterateResult::LEVEL_LEFT);
            }

            if (!rebaseInPlace && currDistance2 <= escapeRadius2) {
                if (z.max() < dz.max() || (refIteration == maxRefIteration && !hasNextChain)) {
                    dz = z;
                    return finish(HNREIterateResult::REBASED);
                }
                if (refIteration == maxRefIteration)
                    return finish(HNREIterateResult::CHAIN_END);
            }

            if (tryRebase(referenceView, z, dz, refIteration, maxRefIteration)) {
                if (checkInteriorAndApply(pixel, dz, dcMax)) {
                    pixel.maxReached = true;
                    return finish(HNREIterateResult::FINISHED);
                }
                if (!SINGLE_CHAIN) {
                    rebasedDz = dz;
                    rebasedIteration = iteration;
                    searchEnd = 0;
                }
            }

            dz = dz.try_normalized_value();

            if (!SINGLE_CHAIN && candidate && currDistance2 < hnreRadiusThreshold &&
                iteration >= candidate->iteration) {
                candidate->z = z;
                candidate->iteration = iteration;
            }

            if (mpaView)
                applyMPApproximation(referenceView, *mpaView, dz, dc, iteration, refIteration,
                                     searchEnd > refIteration ? (searchEnd - refIteration) / 2 : itt::REF_MAX);

            if ((absIteration + 1) % Constants::Fractal::HOTPATH_INTERRUPT_CHECK_INTERVAL == 0 &&
                state.interruptRequested())
                return finish(HNREIterateResult::FINISHED);
        }

        // refine the result
        if (iteration >= maxIter && currDistance2 <= escapeRadius2) {
            pixel.maxReached = true;
        } else if (candidate) {
            dz = candidate->z;
            iteration = candidate->iteration;
        } else {
            assert(prevDistance2 <= bailout2 && currDistance2 >= bailout2);
            const double prevDistance = std::sqrt(prevDistance2);
            const double currDistance = std::sqrt(currDistance2);
            decIter = ptbSettings.smoothIteration
                              ? FrtDecimalizeIterationMethodUtil::getExteriorDoubleValueIterationRatio(
                                        prevDistance, currDistance, generalSettings.bailout)
                              : 0;
        }
        return finish(HNREIterateResult::FINISHED);
    }
} // namespace merutilm::rff2
