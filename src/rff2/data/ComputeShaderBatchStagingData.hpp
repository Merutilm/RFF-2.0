//
// Created by Merutilm on 8/27/26.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <cstdint>
#include "../calc/complex.hpp"
namespace merutilm::rff2 {

    /** The kind of the pipeline. The reference which has only one level uses NONE. */
    enum class ComputeShaderHNREMode { NONE, SPECIAL, GENERAL };

    /** The result of a pixel. It must be the same as CSPR_* in enums.glsl. */
    enum class ComputeShaderPixelResult : uint32_t { RUNNING, COMPLETED, INTERPOLATED, REAL_AXIS };

    template<Number Num, ComputeShaderHNREMode Mode = ComputeShaderHNREMode::NONE>
    struct ComputeShaderBatchStagingData {
        uint64_t iteration = 0;
        uint64_t refIteration = 0;
        complex<Num> dz = {Num(0), Num(0)};
        float distance2 = 0;
    };

    /**
     * HNRE needs more states, so they are appended to the existing data. The pixel is not started if status is 0.
     * It must have the same layout as BatchStagingData of the HNRE shader.
     */
    template<Number Num>
    struct ComputeShaderBatchStagingData<Num, ComputeShaderHNREMode::SPECIAL> : ComputeShaderBatchStagingData<Num> {
        dex accumulatedIteration = dex(0);
        complex<Num> candidateZ = {Num(0), Num(0)};
        uint64_t candidateIteration = 0;
        complex<Num> rebasedDz = {Num(0), Num(0)};
        uint64_t rebasedIteration = 0;
        uint32_t searchEnd = 0;
        uint32_t level = 0;
        uint32_t status = 0;
    };

    template<Number Num>
    struct ComputeShaderBatchStagingData<Num, ComputeShaderHNREMode::GENERAL> : ComputeShaderBatchStagingData<Num> {
        dex accumulatedIteration = dex(0);
        uint32_t segment = 0;
        uint32_t levelUpCount = 0;
        uint32_t level = 0;
        uint32_t status = 0;
    };

    /**
     * The information of a level, uploaded once per image.
     * It must have the same layout as HNRELevel of the shader.
     */
    template<Number Num>
    struct ComputeShaderHNRELevel {
        /** pixel offset -> dc of this level */
        complex<Num> dcScale = {Num(0), Num(0)};
        complex<Num> dcOffset = {Num(0), Num(0)};
        /** z of the upper level -> z of this level */
        complex<Num> inverseDzTransform = {Num(0), Num(0)};
        /** z of this level -> z of the upper level */
        complex<Num> dzTransform = {Num(0), Num(0)};
        dex stepPeriod = dex(0);
        uint64_t maxIteration = 0;
        float radius2 = 0;
        uint32_t firstSegment = 0;
    };

    /**
     * The information of a segment of the reference, uploaded once per image.
     * It must have the same layout as HNRESegment of the shader.
     */
    struct ComputeShaderHNRESegment {
        uint32_t maxRefIteration = 0;
        uint32_t orbitOffset = 0;
        uint32_t tableOffset = 0;
        uint32_t mapperOffset = 0;
        /** 0 if MPA is not used */
        uint32_t tableSize = 0;
        uint32_t level = 0;
        /** the index next to the last segment of the same row */
        uint32_t rowEnd = 0;
    };

    static_assert(sizeof(ComputeShaderBatchStagingData<float, ComputeShaderHNREMode::SPECIAL>) == 96);
    static_assert(sizeof(ComputeShaderBatchStagingData<fex, ComputeShaderHNREMode::SPECIAL>) == 120);
    static_assert(sizeof(ComputeShaderBatchStagingData<float, ComputeShaderHNREMode::GENERAL>) == 64);
    static_assert(sizeof(ComputeShaderBatchStagingData<fex, ComputeShaderHNREMode::GENERAL>) == 72);
    static_assert(sizeof(ComputeShaderHNRELevel<float>) == 64);
    static_assert(sizeof(ComputeShaderHNRELevel<fex>) == 96);
    static_assert(sizeof(ComputeShaderHNRESegment) == 28);
}
