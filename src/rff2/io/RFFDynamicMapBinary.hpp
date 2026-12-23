//
// Created by Merutilm on 2025-05-08.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <filesystem>
#include <vector>

#include "../algorithm/HNREPeriodMat.hpp"
#include "../calc/iteration_types.hpp"
#include "RFFBinary.hpp"
#include "RFFMapBinary.hpp"

namespace merutilm::rff2 {
    struct RFFDynamicMapBinary final : RFFMapBinary{

        dex period;
        double logMaxIteration;
        std::vector<double> logIterations;
        uint32_t width;
        uint32_t height;

        // raw iterations of each level, empty if it is unavailable. (compute shader, version <= 9)
        HNREPeriodMat periodMat;
        std::vector<itt::ptb> iterations;
        std::vector<double> decIterations;

        static const RFFDynamicMapBinary DEFAULT;

        explicit RFFDynamicMapBinary(double logZoom, dex period, double logMaxIteration, std::vector<double> logIterations,
                            uint32_t width, uint32_t height, HNREPeriodMat periodMat = {},
                            std::vector<itt::ptb> iterations = {}, std::vector<double> decIterations = {});

        [[nodiscard]] bool hasRawIterations() const;

        [[nodiscard]] static RFFDynamicMapBinary read(std::ifstream &in);

        [[nodiscard]] static RFFDynamicMapBinary readByID(const std::filesystem::path &dir, uint32_t id);

        void exportAsKeyframe(const std::filesystem::path &dir) const;

        /** Everything is lossless, but it is compressed. (see BytePlaneCodec, PixelDictionary) */
        void write(std::ofstream &out) const;

    private:
        /** Reads the rest of the file after logMaxIteration, version >= 13. */
        [[nodiscard]] static RFFDynamicMapBinary readCompressed(std::ifstream &in, double logZoom, dex period,
                                                                double logMaxIteration, uint32_t width,
                                                                uint32_t height);
    };

}
