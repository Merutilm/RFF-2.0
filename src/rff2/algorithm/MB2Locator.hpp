//
// Created by Merutilm on 2025-05-16.
// Sensitivity-Tapered Multiple Shooting (STMS) Algorithm by GPT-6 Astra on 2026-09-10
// Re-Implemented by Merutilm on 2026-09-13
// Modified by Claude Opus 5.6 on 2026-12-23.

#pragma once
#include "../data/MB2RenderData.hpp"
#include "../parallel/ParallelRenderState.h"
#include "../settings/ExpLocatorSettings.hpp"
#include "MB2LocateProgress.hpp"

namespace merutilm::rff2 {

    struct MB2LocateResult {
        fixed_point_complex center;
        double logZoom{};
    };

    struct MB2LocateStep {
        double logMBScale{};
    };

    /**
     * The current solution of a row. The lower rows are required to solve the higher row
     * because the reference of the higher row can go down to the lower levels.
     */
    struct LocateRow {
        fixed_point_complex c;
        fixed_point_complex fzgAn;
        complex<dex> fzgAnDerivative;
        complex<dex> dcTransform;
        std::vector<ReferenceCheckpoint> checkpoints; // every segment of the row
        std::vector<size_t> checkpointLevels;
        double aimLogZoom = 0;
        int64_t aimExp10 = 0;
    };

    /** The convergence of a row. */
    struct LocateHistory {
        int64_t dcExp10 = 10;
        dex minError = dex::ZERO; // zero if there are no finished steps
        uint32_t stagnantSteps = 0; // the number of steps after minError is updated
    };

    struct BlockResult {
        fixed_point_complex residual;
        fixed_point_complex an;
        fixed_point_complex bn;
    };

    struct ThreadTempCache {
        fixed_point_complex z;
        fixed_point_complex zExpected;
        fixed_point_complex c;
        std::array<fixed_point_decimal, fixed_point_util::TEMPS_COUNT> temps;
    };

    enum class PartitionStatus : uint8_t { SUCCESS, INTERRUPTED, ERROR_Z_ESCAPED };

    class MB2Locator {
        static constexpr double MB2_LOG_ZOOM_OFFSET = 2.f;
        static constexpr uint32_t MAX_STAGNANT_STEPS = 10;
        static constexpr uint32_t MAX_ROW_PASSES = 20;

        const ParallelRenderState &state;
        const ReferenceDataBase &reference;
        const ExpLocatorSettings locSettings;
        const uint32_t threads;
        fixed_point_complex hnreCurrentCenter;
        fixed_point_complex aimZEnd;
        fixed_point_complex temp;
        fixed_point_complex fzgAn;

        std::vector<LocateRow> rows;
        std::vector<ReferenceCheckpoint> checkpoints;
        std::vector<size_t> checkpointLevels;
        std::vector<uint32_t> partitionBlocks; // blocks that require iterations, the others are level transforms

        // the lower levels of the current row, first-order approximations while solving the row
        size_t currentRow = 0;
        std::vector<fixed_point_complex> lowerCenters;
        std::vector<fixed_point_complex> lowerFzgAns;
        std::vector<complex<dex>> lowerScales; // dc of the lower level / dc of the current row

        std::vector<ThreadTempCache> threadTempCaches;
        std::vector<BlockResult> blockResults;
        std::vector<complex<dex>> approxAmplitudes;
        std::vector<PartitionStatus> status;
        std::unique_ptr<MB2LocateProgress> progress;
        FnListeners::FnLocatingMB2W fnLocatingMB2W;
    public:
        explicit MB2Locator(const ParallelRenderState &state, const MB2RenderDataBase &data, const ExpLocatorSettings &locSettings,
                            FnListeners::FnLocatingMB2W &&fnLocatingMB2W);

        RFFResult locate(MB2LocateResult &result);

    private:
        void initRows();

        [[nodiscard]] bool isLevelTransform(const uint32_t blockIndex) const {
            return checkpointLevels[blockIndex] != checkpointLevels[blockIndex + 1] ||
                   checkpoints[blockIndex + 1].refIteration == 0;
        }

        [[nodiscard]] const fixed_point_complex &levelCenter(const size_t level) const {
            return level == currentRow ? hnreCurrentCenter : lowerCenters[level];
        }

        void prepareLowerLevels(size_t rowIndex);

        void translateLowerLevels(const fixed_point_complex &dc, int64_t aimExp10);

        void solveLevelTransforms(int64_t aimExp10);

        [[nodiscard]] int64_t calcPartitionExp10(int64_t dcCurrExp10, int64_t aimExp10, int64_t cutDigitCount) const;

        PartitionStatus processPartition(uint32_t partitionIndex, int64_t dcCurrExp10, int64_t aimExp10,
                                         ThreadTempCache &cache);

        PartitionStatus processPartitions(int64_t dcCurrExp10, int64_t aimExp10, std::mutex &partitionPickerMutex,
                                          uint32_t &processedPartition, ThreadTempCache &cache);

        void hnreTranslateToAim(const fixed_point_complex &fzgAn, fixed_point_complex &dc,
                                 const fixed_point_complex &t, const fixed_point_complex &u);

        void rebaseCheckpoints(const fixed_point_complex &dc, const std::vector<fixed_point_complex> &tt,
                               const std::vector<fixed_point_complex> &ut);

        void calculateAmplitudes(fixed_point_complex &fzgAn, complex<dex> &fzgAn0, complex<dex> &fpgBn,
                                 std::vector<fixed_point_complex> &tt, std::vector<fixed_point_complex> &ut,
                                 int64_t aimExp10);

        static int64_t getCutDigitCount(const complex<dex> &an);

        void prepareApproxAmplitudes();
        void reserveExp10(fixed_point_complex &dc, std::vector<fixed_point_complex> &tt,
                          std::vector<fixed_point_complex> &ut, int64_t aimExp10);
        void setExp10(int64_t exp10);

        void setExp10(fixed_point_complex &dc, std::vector<fixed_point_complex> &tt,
                      std::vector<fixed_point_complex> &ut, int64_t exp10);
        static bool checkAndUpdateHistory(LocateHistory &history, int64_t dcCurrExp10, dex error, bool burst);

        void solvePartitionsParallel(int64_t aimExp10, int64_t dcCurrExp10);

        [[nodiscard]] RFFResult checkPartitionStatus() const;

        RFFResult locateRow(size_t rowIndex, double logMBScaleSum, MB2LocateStep &result);
    };
} // namespace merutilm::rff2
