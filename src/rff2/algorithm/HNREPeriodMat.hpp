//
// Created by Merutilm on 12/9/26.
// Modified by Claude Opus 5.6 on 2026-12-22.
//

#pragma once
#include <span>
#include <vector>
#include "../calc/iteration_types.hpp"
namespace merutilm::rff2 {

    class HNREPeriodMat {
        std::vector<itt::ref> periodMat;
        size_t generatedLevels = 0;

    public:
        HNREPeriodMat() = default;

        /** Restores the matrix from raw data. The result is empty if the size is mismatched. */
        explicit HNREPeriodMat(std::vector<itt::ref> &&raw, const size_t levels) {
            if (raw.size() != offset(levels))
                return;
            periodMat = std::move(raw);
            generatedLevels = levels;
        }

        [[nodiscard]] const std::vector<itt::ref> &getRaw() const { return periodMat; }

        [[nodiscard]] size_t levels() const {
            return generatedLevels;
        }

        size_t appendNew() {
            periodMat.resize(periodMat.size() + generatedLevels + 1, 0);
            return generatedLevels++;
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

        [[nodiscard]] std::vector<dex> mergedPeriodArray() const {
            std::vector<dex> periodArray(generatedLevels);
            for (size_t i = 0; i < generatedLevels; ++i) {
                auto periodPolynomial = getLevelPeriod(i);
                dex sum(periodPolynomial[0]);
                for (size_t j = 0; j < i; ++j) {
                    sum += periodArray[j] * periodPolynomial[j + 1];
                }
                periodArray[i] = sum;
            }
            return periodArray;
        }
    };
} // namespace merutilm::rff2
