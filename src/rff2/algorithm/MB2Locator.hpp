//
// Created by Merutilm on 2025-05-16.
// Sensitivity-Tapered Multiple Shooting (STMS) Algorithm by GPT-6 Astra on 2026-09-10
// Re-Implemented by Merutilm on 2026-09-13
// Modified by Claude Opus 5.6 on 2026-12-23.

#pragma once
#include <optional>

#include "../data/MB2RenderData.hpp"
#include "../parallel/ParallelRenderState.h"
#include "../settings/ExpLocatorSettings.hpp"
#include "MB2LocateProgress.hpp"

namespace merutilm::rff2 {

    struct MB2LocateResult {
        fixed_point_complex center;
        double logZoom{};
    };

    struct BlockResult {
        fixed_point_complex residual;
        fixed_point_complex an;
        fixed_point_complex bn;
        fixed_point_complex anSlopeZ; // d(an) / dz
        fixed_point_complex anSlopeC; // d(an) / dC
        std::optional<int64_t> minFactorExp10; // the minimum of z and an in the partition, by the previous step
    };

    /** The value is translated to (value + offset + slope * dc) by a step of the locator. */
    struct LinearTranslation {
        fixed_point_complex offset;
        fixed_point_complex slope;
    };

    /**
     * The current approximation of a row. Every row is solved at the same time, because the reference of the
     * higher row can go down to the lower levels. dc is defined in the coordinate of the last row.
     */
    struct LocateRow {
        fixed_point_complex c;
        LinearTranslation cTranslation;
        fixed_point_complex fzgAn;
        LinearTranslation lnFzgAnTranslation;
        double logScale = 0; // log10 of (dC of the row / dc)

        std::vector<ReferenceCheckpoint> checkpoints; // every segment of the row
        std::vector<size_t> checkpointLevels;
        std::vector<LinearTranslation> checkpointTranslations;
        std::vector<BlockResult> blockResults;
        std::vector<complex<dex>> approxAmplitudes;

        /** The others require iterations. */
        [[nodiscard]] bool isLevelTransform(const uint32_t blockIndex) const {
            return checkpointLevels[blockIndex] != checkpointLevels[blockIndex + 1] ||
                   checkpoints[blockIndex + 1].refIteration == 0;
        }

        /** The approximation of A. */
        [[nodiscard]] complex<dex> calcFzgAn() const {
            complex<dex> result = complex<dex>::ONE;
            for (const BlockResult &blockResult: blockResults) {
                result = (result * static_cast<complex<dex>>(blockResult.an)).try_normalized_value();
            }
            return result;
        }
    };

    struct LocatePartition {
        size_t rowIndex = 0;
        uint32_t blockIndex = 0;
    };

    /** The convergence of the locator. */
    struct LocateHistory {
        int64_t dcExp10 = 10;
        int64_t newtonRadiusExp10 = INT64_MIN; // the number of digits is doubled by a step, if dc is smaller than it
        dex minError = dex::ZERO; // zero if there are no finished steps
        uint32_t stagnantSteps = 0; // the number of steps after minError is updated
    };

    struct ThreadTempCache {
        fixed_point_complex z;
        fixed_point_complex zExpected;
        fixed_point_complex c;
        std::array<fixed_point_decimal, fixed_point_util::TEMPS_COUNT> temps;

        // lower precision, for the values multiplied by dc
        fixed_point_complex lowZ;
        fixed_point_complex lowAn;
        fixed_point_complex lowTemp;
        std::array<fixed_point_decimal, fixed_point_util::TEMPS_COUNT> lowTemps;
    };

    enum class PartitionStatus : uint8_t { SUCCESS, INTERRUPTED, ERROR_Z_ESCAPED };

    class MB2Locator {
        static constexpr double MB2_LOG_ZOOM_OFFSET = 2.f;
        static constexpr uint32_t MAX_STAGNANT_STEPS = 10;

        const ParallelRenderState &state;
        const ReferenceDataBase &reference;
        const ExpLocatorSettings locSettings;
        const uint32_t threads;
        fixed_point_complex temp;
        LinearTranslation anTranslation; // an of the current block
        fixed_point_complex dc;
        int64_t exp10 = -1; // the precision outside of the partitions

        std::vector<LocateRow> rows;
        std::vector<LocatePartition> partitions; // blocks of every row, except for the level transforms

        std::vector<ThreadTempCache> threadTempCaches;
        LocateHistory history;
        std::vector<PartitionStatus> status;
        std::unique_ptr<MB2LocateProgress> progress;
        FnListeners::FnLocatingMB2W fnLocatingMB2W;
    public:
        explicit MB2Locator(const ParallelRenderState &state, const MB2RenderDataBase &data, const ExpLocatorSettings &locSettings,
                            FnListeners::FnLocatingMB2W &&fnLocatingMB2W);

        RFFResult locate(MB2LocateResult &result);

    private:
        void initRows();

        [[nodiscard]] int64_t calcPartitionExp10(int64_t aimExp10, int64_t cutDigitCount) const;

        [[nodiscard]] int64_t calcLowExp10(const BlockResult &blockResult, int64_t aimExp10,
                                           int64_t blockExp10) const;

        PartitionStatus processPartition(const LocatePartition &partition, int64_t aimExp10, ThreadTempCache &cache);

        /** It must be called before the step of an and bn. */
        static void stepAnSlopes(BlockResult &blockResult, bool zFixed, int64_t lowExp10, ThreadTempCache &cache);

        PartitionStatus processPartitions(int64_t aimExp10, std::mutex &partitionPickerMutex,
                                          uint32_t &processedPartition, ThreadTempCache &cache);

        void solvePartitionsParallel(int64_t aimExp10);

        [[nodiscard]] RFFResult checkPartitionStatus() const;

        void solveLevelTransform(LocateRow &row, uint32_t blockIndex);

        void translateBlock(LocateRow &row, uint32_t blockIndex);

        void multiplyFzgAn(LocateRow &row, const fixed_point_complex &an);

        void translateAn(const LocateRow &row, uint32_t blockIndex);

        void translateNextRow(size_t rowIndex);

        void linearizeRows();

        void solveDc();

        void applyTranslation(fixed_point_complex &value, const LinearTranslation &translation);

        void applyTranslations();

        static int64_t getCutDigitCount(const complex<dex> &an);

        void prepareApproxAmplitudes();

        void setExp10(int64_t exp10);

        bool checkAndUpdateHistory(int64_t dcCurrExp10, dex error);
    };
} // namespace merutilm::rff2
