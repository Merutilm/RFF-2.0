//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

#include "../constants/FractalConstants.hpp"
#include "../data/ReferenceData.hpp"

namespace merutilm::rff2 {

    /**
     * Estimates the progress of STMSLocator from the amount of calculations, not from the number of found digits.
     * The remaining steps are unknown, so they are predicted from the convergence of Newton's method:
     * the number of digits gained by a step is doubled at every step.
     *
     * The unit of distance is the missing digits, which means log10(|dc| / size of the Minibrot).
     */
    class MB2LocateProgress {
        static constexpr double MUL_COST_EXPONENT = 1.5;
        static constexpr double INITIAL_GAIN = 1;
        static constexpr double MIN_GAIN = 0.3; // the distance is halved if it is far from the nucleus
        static constexpr double GAIN_RATIO = 2;

        std::vector<double> rowIterations;
        std::vector<double> rowLogScales; // log10 of (dC of the last row / dC of the row)

        double aimDigits = 0;
        double missingDigits = 0;
        double gain = INITIAL_GAIN;

        double finishedWork = 0;
        double currentWork = 0;
        double remainingWork = 0;

    public:
        explicit MB2LocateProgress(const ReferenceDataBase &reference) :
            rowIterations(reference.hnreRows.size()), rowLogScales(reference.hnreRows.size()) {
            for (size_t i = reference.hnreRows.size(); i > 0; --i) {
                const HNRERowData &data = reference.hnreRows[i - 1];
                for (size_t j = 0; j < data.segmentCount; ++j) {
                    rowIterations[i - 1] +=
                            static_cast<double>(reference.segmentData(data.firstSegment + j).longestPeriod());
                }
                const double logScale = rff_math::log10(data.dcTransform.norm());
                if (i == reference.hnreRows.size()) {
                    aimDigits = logScale;
                } else {
                    rowLogScales[i - 1] = rowLogScales[i] + logScale;
                }
            }
            missingDigits = aimDigits +
                            rff_math::log10(static_cast<complex<dex>>(reference.hnreRows.back().mbNucleusOff).norm());
        }

        /** It must be called before the calculation of a step. */
        void startStep() {
            currentWork = calcStepWork(missingDigits);
            remainingWork = 0;
            double missing = missingDigits - gain;
            for (double nextGain = gain * GAIN_RATIO; missing > 0; nextGain *= GAIN_RATIO) {
                remainingWork += calcStepWork(missing);
                missing -= nextGain;
            }
        }

        /**
         * @param logScale log10 of the inverse of the Minibrot size, in the coordinate of the last row
         * @param logDc log10 of the distance moved by the step, in the same coordinate
         */
        void finishStep(const double logScale, const double logDc) {
            finishedWork += currentWork;
            aimDigits = logScale;

            const double nextMissingDigits = logScale + logDc;
            gain = std::max(MIN_GAIN, missingDigits - nextMissingDigits) * GAIN_RATIO;
            missingDigits = nextMissingDigits;
        }

        [[nodiscard]] float update(const uint32_t partition, const uint32_t partitionCount) const {
            const double finished = finishedWork + currentWork * partition / partitionCount;
            return static_cast<float>(finished / (finishedWork + currentWork + remainingWork));
        }

    private:
        [[nodiscard]] double calcStepWork(const double missing) const {
            // approximation of STMSLocator::calcPartitionExp10()
            const double aim = aimDigits + static_cast<double>(Constants::Fractal::EXP10_ADDITION);
            const double digits = std::clamp(aim / 2 + (aim / 2 - missing) * 4, aim / 2, aim);
            double work = 0;
            for (size_t i = 0; i < rowIterations.size(); ++i) {
                work += rowIterations[i] * std::pow(std::max(1.0, digits + rowLogScales[i]), MUL_COST_EXPONENT);
            }
            return work;
        }
    };
} // namespace merutilm::rff2
