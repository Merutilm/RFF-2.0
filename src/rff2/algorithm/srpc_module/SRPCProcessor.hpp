//
// Created by Merutilm on 11/7/26.
//

#pragma once
#include <vector>

#include <cassert>
#include "SRPCData.hpp"
#include "SRPCSegment.hpp"
namespace merutilm::rff2 {

    // Segment-based Recursive Pattern-approximate Compression (SRPC)
    template<typename Index, typename Data, typename Approx>
    class SRPCProcessor {
        SRPCData<Index, Data> result;
        size_t refIndex = 1;
        SRPCUnit<Index> currentBuildingUnit{};
        std::vector<SRPCSegment<Index>> segmentStack{};

        std::vector<Data> tempBuffer{};
        bool minCompressSizeReached = false;
        uint32_t minCompressSize = 0; // set 0 to disable compression
        Approx approx;

    public:
        explicit SRPCProcessor(uint32_t minCompressSize, size_t initialResultCapacity, Approx approx);

        void put(const Data &value);

        void copy(Index endIndex);

        void flush();

        SRPCData<Index, Data> finish() &&;

    private:
        void addCompressorIfEnough();

        void processSegment(const Data &value);
    };

    template<typename Index, typename Data, typename Approx>
    SRPCProcessor<Index, Data, Approx>::SRPCProcessor(const uint32_t minCompressSize, size_t initialResultCapacity,
                                                      Approx approx) :
        minCompressSize(minCompressSize), approx(std::move(approx)) {
        tempBuffer.reserve(minCompressSize);
        result.compressedArray.reserve(initialResultCapacity);
    }

    template<typename Index, typename Data, typename Approx>
    void SRPCProcessor<Index, Data, Approx>::put(const Data &value) {
        if (minCompressSize > 0 && refIndex < result.compressedArray.size() &&
            approx.approximately(value, result.compressedArray[refIndex])) {
            processSegment(value);
        } else if (segmentStack.empty()) {
            result.compressedArray.push_back(value);
        } else {
            // clear and add compressor unit
            refIndex = 1;
            segmentStack.clear();
            currentBuildingUnit.end = result.uncompressedSize - 1; // without current index
            addCompressorIfEnough();
            if (minCompressSize > 0 && refIndex < result.compressedArray.size() &&
                approx.approximately(value, result.compressedArray[refIndex])) {
                processSegment(value);
            } else {
                result.compressedArray.push_back(value);
            }
        }

        ++result.uncompressedSize;
    }

    template<typename Index, typename Data, typename Approx>
    void SRPCProcessor<Index, Data, Approx>::copy(const Index endIndex) {
        assert(endIndex > 0 && endIndex < result.uncompressedSize);

        segmentStack.clear();
        currentBuildingUnit.end = result.uncompressedSize - 1;
        addCompressorIfEnough();

        if (minCompressSize > 0 && endIndex >= minCompressSize) {
            result.compressor.push_back(SRPCUnit<Index>{.start = result.uncompressedSize,
                                                        .end = result.uncompressedSize + endIndex - 1,
                                                        .recoverIndex = result.compressedArray.size()});
        } else {
            // smaller compressor does not exist
            assert(result.compressor.empty() || result.compressor.front().start > endIndex);
            for (size_t i = 1; i <= endIndex; ++i) {
                result.compressedArray.push_back(result.compressedArray[i]);
            }
        }
        refIndex = 1;
        result.uncompressedSize += endIndex;
    }
    template<typename Index, typename Data, typename Approx>
    void SRPCProcessor<Index, Data, Approx>::flush() {
        if (segmentStack.empty()) return;
        segmentStack.clear();
        currentBuildingUnit.end = result.uncompressedSize - 1;
        addCompressorIfEnough();
        refIndex = 1;
    }

    template<typename Index, typename Data, typename Approx>
    SRPCData<Index, Data> SRPCProcessor<Index, Data, Approx>::finish() && {
        if (!segmentStack.empty()) {
            currentBuildingUnit.end = result.uncompressedSize - 1;
            addCompressorIfEnough();
        }
        return std::move(result);
    }

    template<typename Index, typename Data, typename Approx>
    void SRPCProcessor<Index, Data, Approx>::addCompressorIfEnough() {
        if (minCompressSizeReached) {
            currentBuildingUnit.recoverIndex = result.compressedArray.size();
            result.compressor.push_back(currentBuildingUnit);
            minCompressSizeReached = false;
        } else {
            for (const auto &v: tempBuffer) {
                result.compressedArray.push_back(v);
            }
            tempBuffer.clear();
        }
    }

    template<typename Index, typename Data, typename Approx>
    void SRPCProcessor<Index, Data, Approx>::processSegment(const Data &value) {
        if (segmentStack.empty()) {
            assert(refIndex == 1);
            const auto maxCompressionSize = result.uncompressedSize - 1;
            // pushing root segment
            segmentStack.push_back({
                    .remained = maxCompressionSize,
                    .maxCompressionSize = maxCompressionSize,
                    .referenceIndexToRecover = refIndex,
                    .nextChildUnitIndex = 0,
            });
            currentBuildingUnit.start = result.uncompressedSize;
        }

        SRPCSegment<Index> *topPtr = &segmentStack.back();
        assert(topPtr->remained > 0);
        --topPtr->remained;
        ++refIndex;

        // push_back or clear
        if (!minCompressSizeReached) {
            if (tempBuffer.size() < minCompressSize) {
                tempBuffer.push_back(value);
            }
            if (tempBuffer.size() == minCompressSize) {
                minCompressSizeReached = true;
                tempBuffer.clear();
            }
        }

        if (topPtr->remained == 0) {
            // if 'remained' is zero, pop and do recover
            SRPCUtils::popEndedSegments<Index>(topPtr, segmentStack, refIndex);
            if (segmentStack.empty()) {
                // if root segment is deleted, add compressor unit
                topPtr = nullptr;
                currentBuildingUnit.end = result.uncompressedSize;
                addCompressorIfEnough(); // containing current index
            }
        }
        if (topPtr && topPtr->nextChildUnitIndex < result.compressor.size()) {
            const auto &unit = result.compressor[topPtr->nextChildUnitIndex];
            if (topPtr->remained > 0 && unit.start - 1 == topPtr->maxCompressionSize - topPtr->remained) {
                const auto maxCompressionSize = std::min(unit.range(), topPtr->remained);
                // pushing child segment (referencing area may also be deleted by other compressor unit)
                ++topPtr->nextChildUnitIndex;
                segmentStack.push_back({.remained = maxCompressionSize,
                                        .maxCompressionSize = maxCompressionSize,
                                        .referenceIndexToRecover = refIndex,
                                        .nextChildUnitIndex = 0});
                topPtr = &segmentStack[segmentStack.size() - 2];
                // if vector resizes, top pointer may be a dangling pointer
                refIndex = 1;
            }
        }
    }
} // namespace merutilm::rff2
