//
// Created by Merutilm on 2025-05-16.
// Sensitivity-Tapered Multiple Shooting (STMS) Algorithm by GPT-6 Astra on 2026-09-10
// Re-Implemented by Merutilm on 2026-09-13

#pragma once
#include "../data/MB2RenderData.hpp"
#include "../parallel/ParallelRenderState.h"
#include "../settings/ExpLocatorSettings.hpp"

namespace merutilm::rff2 {

    struct MB2LocateResult {
        fixed_point_complex center;
        double logZoom{};
    };

    struct MB2LocateStep {
        double logMBScale{};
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

    enum class PartitionStatus : uint8_t { SUCCESS, INTERRUPTED, ERROR_BURST_Z_ESCAPED };

    class MB2Locator {
        static constexpr double MB2_LOG_ZOOM_OFFSET = 2.f;
        static constexpr uint32_t EXP10_HISTORY_LENGTH = 10;

        const ParallelRenderState &state;
        const ReferenceDataBase &reference;
        const ExpLocatorSettings locSettings;
        const uint32_t threads;
        fixed_point_complex hnreCurrentCenter;
        fixed_point_complex aimZEnd;
        fixed_point_complex temp;
        fixed_point_complex fzgAn;

        std::vector<ReferenceCheckpoint> checkpoints;
        std::vector<ThreadTempCache> threadTempCaches;
        std::vector<BlockResult> blockResults;
        std::vector<complex<dex>> approxAmplitudes;
        std::vector<PartitionStatus> status;
        FnListeners::FnLocatingMB2W fnLocatingMB2W;
    public:
        explicit MB2Locator(const ParallelRenderState &state, const MB2RenderDataBase &data, const ExpLocatorSettings &locSettings,
                            FnListeners::FnLocatingMB2W &&fnLocatingMB2W);

        RFFResult locate(MB2LocateResult &result);

    private:


        PartitionStatus processPartition(uint32_t partitionIndex, int64_t dcCurrExp10, int64_t aimExp10,
                                         ThreadTempCache &cache);

        PartitionStatus processPartitions(int64_t dcCurrExp10, int64_t aimExp10, std::mutex &partitionPickerMutex,
                                          uint32_t &processedPartition, ThreadTempCache &cache);

        void hnreTranslateToAim(const fixed_point_complex &fzgAn, fixed_point_complex &dc,
                                 const fixed_point_complex &t, const fixed_point_complex &u);

        void rebaseCheckpoints(const fixed_point_complex &dc, const std::vector<fixed_point_complex> &tt,
                               const std::vector<fixed_point_complex> &ut);

        void calculateAmplitudes(fixed_point_complex &fzgAn, complex<dex> &fzgAn0, complex<dex> &fpgBn,
                                 std::vector<fixed_point_complex> &tt, std::vector<fixed_point_complex> &ut);

        static int64_t getCutDigitCount(const complex<dex> &an);

        void prepareApproxAmplitudes();
        void reserveExp10(fixed_point_complex &dc, std::vector<fixed_point_complex> &tt,
                          std::vector<fixed_point_complex> &ut, int64_t aimExp10);
        void setExp10(int64_t exp10);

        void setExp10(fixed_point_complex &dc, std::vector<fixed_point_complex> &tt,
                      std::vector<fixed_point_complex> &ut, int64_t exp10);
        static bool checkAndUpdateHistory(std::array<int64_t, EXP10_HISTORY_LENGTH> &exp10History, int64_t dcCurrExp10, bool burst);

        void solvePartitionsParallel(int64_t aimExp10, int64_t dcCurrExp10);

        bool shouldAbort();

        RFFResult locate(const HNREDataBase &data, double logMBScaleSum, MB2LocateStep &result);
    };
} // namespace merutilm::rff2
