//
// Created by Merutilm on 2025-05-16.
// Sensitivity-Tapered Multiple Shooting (STMS) Algorithm by GPT-6 Astra on 2026-09-10
// Re-Implemented by Merutilm on 2026-09-13

#pragma once
#include <vector>
#include <ranges>

#include "../algorithm/ReferenceCheckpoint.hpp"
#include "../app/FnListeners.hpp"
#include "../calc/complex.hpp"
#include "../calc/fixed_point_complex.hpp"
#include "../parallel/ParallelRenderState.h"
#include "../settings/Settings.h"
#include "RFFResult.hpp"

namespace merutilm::rff2 {
    struct MB2NucleusInfo {
        fixed_point_complex nucleus;
        fixed_point_complex fzgAn;
        complex<dex> fpgBn;
    };


    struct MB2LocateResult {
        fixed_point_complex center;
        double logZoom{};
    };

    struct BlockResult {
        fixed_point_complex residual;
        fixed_point_complex an;
        fixed_point_complex bn;
        fixed_point_complex fzgAn;
        complex<dex> fzgAn0;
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
        const FrtReferenceSettings refSettings;
        const FrtGeneralSettings generalSettings;
        const ExpLocatorSettings locSettings;


        fixed_point_complex prevCenter;
        fixed_point_complex currCenter;
        fixed_point_complex dcNucleus;
        fixed_point_complex temp;
        std::vector<ReferenceCheckpoint> checkpoints;
        std::vector<ThreadTempCache> threadTempCaches;
        std::vector<BlockResult> blockResults;
        std::vector<complex<dex>> approxAmplitudes;
        std::vector<PartitionStatus> status;

        std::array<int64_t, EXP10_HISTORY_LENGTH> exp10History{-10};

        FnListeners::FnLocatingMB2W fnLocatingMB2W;

    public:
        explicit MB2Locator(const ParallelRenderState &state, const fixed_point_complex &refCenter, const fixed_point_complex &nucleusApprox,
                   std::vector<ReferenceCheckpoint> checkpoints, const FrtReferenceSettings &refSettings,
                   const FrtGeneralSettings &generalSettings, const ExpLocatorSettings &locSettings,
                   FnListeners::FnLocatingMB2W &&fnLocatingMB2W);


        RFFResult stmsLocateNucleus(int64_t aimExp10, MB2NucleusInfo *nucleusInfo) &&;

        RFFResult stmsLocate(dex dcMax, MB2LocateResult *locateResult) &&;

    private:
        PartitionStatus processPartition(uint32_t partitionIndex, int64_t dcCurrExp10, int64_t aimExp10,
                                         ThreadTempCache &cache);

        PartitionStatus processPartitions(int64_t dcCurrExp10, int64_t aimExp10, std::mutex &partitionPickerMutex,
                                          uint32_t &processedPartition, ThreadTempCache &cache);

        void translateCenter(const fixed_point_complex &t, const fixed_point_complex &u);

        void rebaseCheckpoints(const std::vector<fixed_point_complex> &tt, const std::vector<fixed_point_complex> &ut);

        void calculateAmplitudes(fixed_point_complex &fzgAn, complex<dex> &fzgAn0, complex<dex> &fpgBn,
                                 std::vector<fixed_point_complex> &tt, std::vector<fixed_point_complex> &ut);

        static int64_t getCutDigitCount(const complex<dex> &an);

        void prepareApproxAmplitudes();
        void reserveExp10(std::vector<fixed_point_complex> &tt, std::vector<fixed_point_complex> &ut, int64_t aimExp10);
        void setFieldExp10(int64_t exp10);

        static void setExp10(fixed_point_complex &fzgAn, std::vector<fixed_point_complex> &tt,
                             std::vector<fixed_point_complex> &ut, int64_t exp10);

        bool checkAndUpdateHistory(int64_t dcCurrExp10);

        void solvePartitionsParallel(int64_t aimExp10, int64_t dcCurrExp10);

        static void calcLogZoomAndDcScale(const complex<dex> &fzgAn, const complex<dex> &fpgBn, complex<dex> &mbScale,
                                          double &aimLogZoom, int64_t &aimExp10);

        bool shouldAbort();

    };
} // namespace merutilm::rff2
