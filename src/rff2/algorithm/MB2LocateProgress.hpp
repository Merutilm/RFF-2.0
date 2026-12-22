//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <algorithm>
#include <cmath>
#include <numeric>
#include <vector>

#include "../constants/FractalConstants.hpp"
#include "../data/ReferenceData.hpp"

namespace merutilm::rff2 {

    /**
     * Estimates the progress of MB2Locator from the amount of calculations, not from the number of found digits.
     * The remaining steps are unknown, so they are predicted from the convergence of Newton's method:
     * the number of digits gained by a step is doubled at every step.
     *
     * The unit of distance is the missing digits, which means log10(|dc| / size of the Minibrot).
     * It is the same in every row, because both of them are multiplied by the same transform.
     */
    class MB2LocateProgress {
        static constexpr double MUL_COST_EXPONENT = 1.5;
        static constexpr double INITIAL_GAIN = 1;
        static constexpr double MIN_GAIN = 0.3; // the distance is halved if it is far from the nucleus
        static constexpr double PASS_DIGITS_RATIO = 1.5; // the found digits of a pass / that of the previous pass

        std::vector<double> rowIterations;
        std::vector<double> rowLogScales;
        const bool repeatable; // the solution of the higher row depends on the lower rows

        size_t row = 0;
        bool passStarted = false;
        double passMissingDigits = 0;
        double missingDigits = 0;
        double gain = INITIAL_GAIN;

        double finishedWork = 0;
        double currentWork = 0;
        double remainingWork = 0;
        double progress = 0;

    public:
        explicit MB2LocateProgress(const ReferenceDataBase &reference, const bool repeatable) : repeatable(repeatable) {
            for (const HNRERowData &data: reference.hnreRows) {
                double iterations = 0;
                for (size_t i = 0; i < data.segmentCount; ++i) {
                    iterations += static_cast<double>(reference.segmentData(data.firstSegment + i).longestPeriod());
                }
                rowIterations.push_back(iterations);
                rowLogScales.push_back(rff_math::log10(data.dcTransform.norm()));
            }
            const dex nucleusOff = static_cast<complex<dex>>(reference.hnreRows.back().mbNucleusOff).norm();
            passMissingDigits = nucleusOff.is_zero() ? 0 : rowLogScales.back() + rff_math::log10(nucleusOff);
        }

        void startRow(const size_t rowIndex) {
            row = rowIndex;
            if (row == rowLogScales.size() - 1)
                passStarted = false;
            missingDigits = passMissingDigits;
            gain = INITIAL_GAIN;
        }

        /** It must be called before the calculation of a step. */
        void startStep() {
            currentWork = calcStepWork(row, missingDigits);
            remainingWork = calcRowWork(row, missingDigits, gain) - currentWork + calcLowerRowsWork(row, passMissingDigits);

            double next = passMissingDigits;
            while (repeatable && next > 0) {
                next = calcNextPassMissingDigits(next);
                remainingWork += calcLowerRowsWork(rowLogScales.size(), next);
            }
        }

        /**
         * @param logScale log10 of the inverse of the Minibrot size, in the coordinate of the current row
         * @param logDc log10 of the distance moved by the step, in the same coordinate
         */
        void finishStep(const double logScale, const double logDc) {
            finishedWork += currentWork;
            rowLogScales[row] = logScale;

            const double nextMissingDigits = logScale + logDc;
            gain = std::max(MIN_GAIN, missingDigits - nextMissingDigits) * 2;
            missingDigits = nextMissingDigits;
            if (!passStarted) {
                // the first step of a pass measures the actual distance
                passMissingDigits = missingDigits;
                passStarted = true;
            }
        }

        /** The prediction can be changed at every step, but the result never decreases. */
        [[nodiscard]] float update(const uint32_t partition, const uint32_t partitionCount) {
            const double finished = finishedWork + currentWork * partition / partitionCount;
            progress = std::max(progress, finished / (finishedWork + currentWork + remainingWork));
            return static_cast<float>(progress);
        }

    private:
        /** log10 of the inverse of the Minibrot size, in the coordinate of the given row */
        [[nodiscard]] double calcAimDigits(const size_t rowIndex) const {
            return std::accumulate(rowLogScales.begin() + static_cast<int64_t>(rowIndex), rowLogScales.end(), 0.0);
        }

        [[nodiscard]] double calcStepWork(const size_t rowIndex, const double missing) const {
            // the same rule as MB2Locator::calcPartitionExp10()
            const double aim = calcAimDigits(rowIndex) + static_cast<double>(Constants::Fractal::EXP10_ADDITION);
            const double digits = std::clamp(aim / 2 + (aim / 2 - missing) * 4, aim / 2, aim);
            return rowIterations[rowIndex] * std::pow(std::max(1.0, digits), MUL_COST_EXPONENT);
        }

        /** The work of the row until the missing digits become zero. At least one step is required. */
        [[nodiscard]] double calcRowWork(const size_t rowIndex, double missing, double nextGain) const {
            double work = 0;
            do {
                work += calcStepWork(rowIndex, missing);
                missing -= nextGain;
                nextGain *= 2;
            } while (missing > 0);
            return work;
        }

        [[nodiscard]] double calcLowerRowsWork(const size_t rowEnd, const double missing) const {
            double work = 0;
            for (size_t i = 0; i < rowEnd; ++i) {
                work += calcRowWork(i, missing, INITIAL_GAIN);
            }
            return work;
        }

        [[nodiscard]] double calcNextPassMissingDigits(const double missing) const {
            const double aim = rowLogScales.back();
            return aim - std::max(1.0, aim - missing) * PASS_DIGITS_RATIO;
        }
    };
} // namespace merutilm::rff2
