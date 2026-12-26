//
// Created by Merutilm on 12/9/26.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <algorithm>
#include <functional>
#include <span>
#include <vector>
#include "../calc/iteration_types.hpp"
#include "../calc/rff_math.hpp"
#include "HNREOmittedPeriods.hpp"
namespace merutilm::rff2 {

    class HNREPeriodMat {
        std::vector<itt::ref> periodMat;
        size_t generatedLevels = 0;
        HNREOmittedPeriods omittedPeriods;
        dex unit = dex::ONE; // the entire period of omittedPeriods

    public:
        HNREPeriodMat() = default;

        /**
         * The levels below the lowest one are omitted, so a single iteration of the lowest level is the entire period of them.
         * @param omittedPeriods the periods of the omitted levels
         */
        explicit HNREPeriodMat(HNREOmittedPeriods &&omittedPeriods) :
            omittedPeriods(std::move(omittedPeriods)), unit(this->omittedPeriods.calcPeriod()) {}

        /** Restores the matrix from raw data. The result is empty if the size is mismatched. */
        explicit HNREPeriodMat(std::vector<itt::ref> &&raw, const size_t levels) {
            if (raw.size() != offset(levels))
                return;
            periodMat = std::move(raw);
            generatedLevels = levels;
        }

        [[nodiscard]] const std::vector<itt::ref> &getRaw() const { return periodMat; }

        [[nodiscard]] const HNREOmittedPeriods &getOmittedPeriods() const { return omittedPeriods; }

        /** The iterations of a single step of the lowest level. */
        [[nodiscard]] dex getUnit() const { return unit; }

        [[nodiscard]] size_t levels() const {
            return generatedLevels;
        }

        size_t appendNew() {
            periodMat.resize(periodMat.size() + generatedLevels + 1, 0);
            return generatedLevels++;
        }

        /** Appends a level which has the same coefficients as the given row. */
        void append(const std::span<const itt::ref> row) {
            assert(row.size() == generatedLevels + 1);
            periodMat.insert(periodMat.end(), row.begin(), row.end());
            ++generatedLevels;
        }

        void removeLast() {
            assert(generatedLevels > 0);
            --generatedLevels;
            periodMat.resize(offset(generatedLevels));
        }

        /**
         * Compares two period polynomials from the highest coefficient.
         * If both of them are normalized, the result is same as the comparison of the actual periods.
         */
        [[nodiscard]] static bool isSmaller(const std::span<const itt::ref> lhs, const std::span<const itt::ref> rhs) {
            return std::ranges::lexicographical_compare(lhs.rbegin(), lhs.rend(), rhs.rbegin(), rhs.rend());
        }

        /**
         * Adds a step of the given level and carries it. The length of a step is 1 if the level is 0, or the period of
         * the row (level - 1). The result is unique for the total period, regardless of the order of steps.
         */
        void addStep(const std::span<itt::ref> period, const size_t level) const {
            ++period[level];
            for (size_t i = level; i + 1 < period.size(); ++i) {
                if (!isSmaller(period.first(i + 1), getLevelPeriod(i)))
                    normalize(period, i);
            }
        }

        /**
         * Every row must be reachable by counting from zero:
         * if the lower part of a row reaches the period of a lower level, it must be carried to the next coefficient.
         */
        [[nodiscard]] bool isNormalized() const {
            for (size_t i = 0; i < generatedLevels; ++i) {
                const std::span row = getLevelPeriod(i);
                if (row.back() == 0)
                    return false;
                for (size_t j = 0; j < i; ++j) {
                    if (!isSmaller(row.first(j + 1), getLevelPeriod(j)))
                        return false;
                }
            }
            return true;
        }

        /** true if the period of each level is a multiple of the lower level. */
        [[nodiscard]] bool isDiagonal() const {
            for (size_t i = 0; i < generatedLevels; ++i) {
                if (std::ranges::any_of(getLevelPeriod(i).first(i), [](const itt::ref v) { return v != 0; }))
                    return false;
            }
            return true;
        }

        [[nodiscard]] static size_t offset(const size_t level) {
            return level * (level + 1) / 2;
        }

        [[nodiscard]] std::span<itt::ref> getLevelPeriod(const size_t level) {
            return {periodMat.data() + offset(level), level + 1};
        }

        [[nodiscard]] std::span<const itt::ref> getLevelPeriod(const size_t level) const {
            return {periodMat.data() + offset(level), level + 1};
        }

        /**
         * Whether the iterations of each level have the same meaning in both matrices. The last period is only the total
         * length of the reference, so it is not used by them.
         */
        [[nodiscard]] bool isCompatible(const HNREPeriodMat &other) const {
            const size_t shared = std::min(generatedLevels, other.generatedLevels);
            return shared > 0 && omittedPeriods == other.omittedPeriods &&
                   std::ranges::equal(std::span(periodMat).first(offset(shared - 1)),
                                      std::span(other.periodMat).first(offset(shared - 1)));
        }

        /**
         * Changes the number of the levels without changing the total iterations. The result can be not normalized.
         * @param iterations iterations of each level
         * @param target the number of the levels
         */
        [[nodiscard]] std::vector<itt::ptb> toLevels(const std::span<const itt::ptb> iterations,
                                                     const size_t target) const {
            std::vector<itt::ptb> result(iterations.begin(), iterations.end());
            while (result.size() > target) {
                const itt::ptb upper = result.back();
                result.pop_back();
                const std::span<const itt::ref> period = getLevelPeriod(result.size() - 1);
                for (size_t i = 0; i < result.size(); ++i) {
                    result[i] += upper * period[i];
                }
            }
            result.resize(target, 0);
            return result;
        }

        /**
         * The difference of the total iterations, lhs - rhs. Unlike mergedPeriodArray(), each level is expanded to the
         * lower levels from the top. The large values are cancelled first, so the small difference is always exact.
         * @param lhs iterations of each level, it does not have to be normalized
         * @param rhs same as lhs, the length must be the same
         */
        template<Number Num>
        [[nodiscard]] Num calcDifference(const std::span<const itt::ptb> lhs,
                                         const std::span<const itt::ptb> rhs) const {
            assert(!lhs.empty() && lhs.size() == rhs.size() && lhs.size() <= generatedLevels + 1);
            thread_local std::vector<int64_t> levelDifferences;
            levelDifferences.resize(lhs.size());
            for (size_t i = 0; i < lhs.size(); ++i) {
                levelDifferences[i] = static_cast<int64_t>(lhs[i] - rhs[i]);
            }
            const Num difference = expandDifference<Num>(levelDifferences);
            return omittedPeriods.levels > 0 ? rff_math::try_normalized_value(difference * static_cast<Num>(unit))
                                             : difference;
        }

        /**
         * Converts the difference of each level to the difference of the total iterations.
         * @param levelDifferences it can be the weighted sum of multiple differences
         * @return the ratio to getUnit(), so it is not extremely large even if many levels are omitted
         */
        template<Number Num>
        [[nodiscard]] Num expandDifference(const std::span<const int64_t> levelDifferences) const {
            assert(!levelDifferences.empty() && levelDifferences.size() <= generatedLevels + 1);
            thread_local std::vector<Num> differences;
            differences.resize(levelDifferences.size());
            for (size_t i = 0; i < levelDifferences.size(); ++i) {
                differences[i] = Num(static_cast<double>(levelDifferences[i]));
            }
            for (size_t i = levelDifferences.size() - 1; i > 0; --i) {
                const Num upper = rff_math::try_normalized_value(differences[i]);
                const std::span<const itt::ref> period = getLevelPeriod(i - 1);
                for (size_t j = 0; j < i; ++j) {
                    differences[j] += upper * Num(static_cast<double>(period[j]));
                }
            }
            return rff_math::try_normalized_value(differences[0]);
        }

        /** Whether the difference of the total iterations can be larger than the range of double. */
        [[nodiscard]] bool isDexRequired() const {
            constexpr double MAX_DOUBLE_LOG_PERIOD = 280;
            const std::vector<dex> periods = mergedPeriodArray();
            return !periods.empty() && rff_math::log10(periods.back()) > MAX_DOUBLE_LOG_PERIOD;
        }

        [[nodiscard]] std::vector<dex> mergedPeriodArray() const {
            std::vector<dex> periodArray(generatedLevels);
            for (size_t i = 0; i < generatedLevels; ++i) {
                auto periodPolynomial = getLevelPeriod(i);
                dex sum = unit * dex(periodPolynomial[0]);
                for (size_t j = 0; j < i; ++j) {
                    sum += periodArray[j] * periodPolynomial[j + 1];
                }
                periodArray[i] = rff_math::try_normalized_value(sum);
            }
            return periodArray;
        }

    private:
        /**
         * Moves the overflowed or negative part to the next coefficient,
         * so that 0 <= (the value of the first row+1 coefficients) < (the period of the row).
         * The coefficients can be negative temporarily, so they are treated as signed integers.
         */
        void normalize(const std::span<itt::ref> period, const size_t row) const {
            const std::span lower = period.first(row + 1);
            const std::span target = getLevelPeriod(row);
            if (row > 0)
                normalize(period, row - 1);
            while (static_cast<int64_t>(lower.back()) < 0) {
                std::ranges::transform(lower, target, lower.begin(), std::plus());
                --period[row + 1];
                if (row > 0)
                    normalize(period, row - 1);
            }
            while (!isSmaller(lower, target)) {
                std::ranges::transform(lower, target, lower.begin(), std::minus());
                ++period[row + 1];
                if (row > 0)
                    normalize(period, row - 1);
            }
        }
    };
} // namespace merutilm::rff2
