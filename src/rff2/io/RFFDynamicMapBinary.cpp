//
// Created by Merutilm on 2025-05-08.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#include "RFFDynamicMapBinary.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <span>

#include "../app/IOUtilities.h"
#include "../constants/Constants.hpp"
#include "../parallel/ParallelRange.hpp"
#include "BytePlaneCodec.hpp"
#include "PixelDictionary.hpp"

namespace merutilm::rff2 {

    constexpr static uint32_t MAX_LEVELS = 4096;

    inline const RFFDynamicMapBinary RFFDynamicMapBinary::DEFAULT =
            RFFDynamicMapBinary(0, dex(0), 0, std::vector<double>(), 0, 0);

    RFFDynamicMapBinary::RFFDynamicMapBinary(const double logZoom, const dex period, const double logMaxIteration,
                                             std::vector<double> logIterations, const uint32_t width,
                                             const uint32_t height, HNREPeriodMat periodMat,
                                             std::vector<itt::ptb> iterations, std::vector<double> decIterations) :
        RFFMapBinary(logZoom), period(period), logMaxIteration(logMaxIteration),
        logIterations(std::move(logIterations)), width(width), height(height),
        periodMat(std::move(periodMat)), iterations(std::move(iterations)), decIterations(std::move(decIterations)) {
        static_assert(RFFBinaryRequirements<RFFDynamicMapBinary>);
    }

    bool RFFDynamicMapBinary::hasRawIterations() const {
        const size_t len = static_cast<size_t>(width) * height;
        return periodMat.levels() > 0 && iterations.size() == len * periodMat.levels() && decIterations.size() == len;
    }


    RFFDynamicMapBinary RFFDynamicMapBinary::read(std::ifstream &in) {

        uint32_t wh = 0;
        const uint32_t version = readVersion(in, reinterpret_cast<std::byte *>(&wh));

        uint32_t w;
        uint32_t h;
        double lz;
        if (version == 0) {
            w = static_cast<uint16_t>(wh & 0xffffU);
            h = static_cast<uint16_t>((wh >> 16u) & 0xffffU);
            float z;
            IOUtilities::readAndDecode(in, &z);
            lz = z;
        } else if (version <= 8){
            uint16_t w16;
            uint16_t h16;
            IOUtilities::readAndDecode(in, &w16);
            IOUtilities::readAndDecode(in, &h16);
            IOUtilities::readAndDecode(in, &lz);
            w = w16;
            h = h16;
        } else {
            IOUtilities::readAndDecode(in, &w);
            IOUtilities::readAndDecode(in, &h);
            IOUtilities::readAndDecode(in, &lz);
        }

        dex p(0);
        double lm(0);

        if (version <= 4) {
            uint64_t p64;
            uint64_t m64;
            IOUtilities::readAndDecode(in, &p64);
            IOUtilities::readAndDecode(in, &m64);
            p = dex(p64);
            lm = std::log10(static_cast<double>(m64));
        } else if (version <= 6) {
            uint64_t pSize = 0;
            uint64_t mSize = 0;
            itt::uint128_t p1;
            itt::uint128_t m1;
            IOUtilities::readAndDecode(in, &pSize);
            IOUtilities::readAndDecode(in, &p1);
            IOUtilities::readAndDecode(in, &mSize);
            IOUtilities::readAndDecode(in, &m1);
            p = dex(p1);
            lm = std::log10(static_cast<double>(m1));
        } else {
            IOUtilities::readAndDecode(in, &p);
            IOUtilities::readAndDecode(in, &lm);
        }

        if (version >= 13)
            return readCompressed(in, lz, p, lm, w, h);

        auto i = std::vector<double>(w * h);
        IOUtilities::readAndDecode(in, &i);

        if (version <= 6) {
            for (size_t j = 0; j < i.size(); ++j) {
                i[j] = std::log10(i[j]);
            }
        }

        if (version >= 10) {
            uint32_t levels = 0;
            IOUtilities::readAndDecode(in, &levels);
            // a level at least doubles the period, so the larger one is a corrupted file
            if (in.good() && levels > 0 && levels <= MAX_LEVELS) {
                std::vector<itt::ref> rawMat(HNREPeriodMat::offset(levels));
                std::vector<itt::ptb> iterations(i.size() * levels);
                std::vector<double> decIterations(i.size());
                IOUtilities::readAndDecode(in, &rawMat);
                IOUtilities::readAndDecode(in, &iterations);
                IOUtilities::readAndDecode(in, &decIterations);
                if (in.good()) {
                    return RFFDynamicMapBinary{lz,
                                               p,
                                               lm,
                                               std::move(i),
                                               w,
                                               h,
                                               HNREPeriodMat(std::move(rawMat), levels),
                                               std::move(iterations),
                                               std::move(decIterations)};
                }
            }
        }
        return RFFDynamicMapBinary{lz, p, lm, std::move(i), w, h};
    }

    RFFDynamicMapBinary RFFDynamicMapBinary::readByID(const std::filesystem::path &dir, const uint32_t id) {
        return importFile<RFFDynamicMapBinary>(dir / IOUtilities::fileNameFormat(id, Constants::File::EXT_DYNAMIC_MAP));
    }


    void RFFDynamicMapBinary::exportAsKeyframe(const std::filesystem::path &dir) const {
        exportFile(*this, IOUtilities::generateFilename(dir, Constants::File::EXT_DYNAMIC_MAP, nullptr));
    }

    void RFFDynamicMapBinary::write(std::ofstream &out) const {
        IOUtilities::encodeAndWrite(out, width);
        IOUtilities::encodeAndWrite(out, height);
        IOUtilities::encodeAndWrite(out, logZoom);
        IOUtilities::encodeAndWrite(out, period);
        IOUtilities::encodeAndWrite(out, logMaxIteration);

        const uint32_t levels = hasRawIterations() ? static_cast<uint32_t>(periodMat.levels()) : 0;
        IOUtilities::encodeAndWrite(out, levels);

        PixelDictionary dictionary;
        std::vector arrays = {std::as_bytes(std::span(logIterations))};
        if (levels > 0) {
            dictionary = PixelDictionary::from(iterations, levels, decIterations);
            IOUtilities::encodeAndWrite(out, periodMat.getRaw());
            IOUtilities::encodeAndWrite(out, static_cast<uint64_t>(dictionary.size()));
            arrays.push_back(std::as_bytes(std::span(dictionary.references)));
            for (const std::vector<uint64_t> &column: dictionary.columns) {
                arrays.push_back(std::as_bytes(std::span(column)));
            }
        }

        const auto planes = BytePlaneCodec::encode(arrays, width);
        if (!planes) {
            out.setstate(std::ios::failbit);
            return;
        }
        for (const BytePlaneCodec::Plane &plane: *planes) {
            IOUtilities::encodeAndWrite(out, static_cast<uint64_t>(plane.size()));
            IOUtilities::encodeAndWrite(out, reinterpret_cast<const char *>(plane.data()), plane.size());
        }
    }

    RFFDynamicMapBinary RFFDynamicMapBinary::readCompressed(std::ifstream &in, const double logZoom, const dex period,
                                                            const double logMaxIteration, const uint32_t width,
                                                            const uint32_t height) {
        const size_t len = static_cast<size_t>(width) * height;
        uint32_t levels = 0;
        uint64_t distinctPixels = 0;
        IOUtilities::readAndDecode(in, &levels);
        if (!in.good() || levels > MAX_LEVELS)
            return DEFAULT;

        std::vector<itt::ref> rawMat(HNREPeriodMat::offset(levels));
        if (levels > 0) {
            IOUtilities::readAndDecode(in, &rawMat);
            IOUtilities::readAndDecode(in, &distinctPixels);
        }
        if (!in.good() || distinctPixels > len)
            return DEFAULT;

        const auto position = in.tellg();
        in.seekg(0, std::ios::end);
        auto remained = static_cast<uint64_t>(in.tellg() - position);
        in.seekg(position);

        // log-iterations, references, the iterations of each level, and the decimal
        std::vector<BytePlaneCodec::Plane> planes((levels > 0 ? levels + 3 : 1) * BytePlaneCodec::PLANES_PER_ARRAY);
        for (BytePlaneCodec::Plane &plane: planes) {
            uint64_t size = 0;
            IOUtilities::readAndDecode(in, &size);
            if (!in.good() || size > remained)
                return DEFAULT;
            plane.resize(size);
            IOUtilities::readAndDecode(in, size, reinterpret_cast<char *>(plane.data()));
            remained -= size;
        }
        const size_t imagePlanes = std::min(planes.size(), 2 * BytePlaneCodec::PLANES_PER_ARRAY);
        if (!in.good() || !BytePlaneCodec::isSizeMatched(std::span(planes).first(imagePlanes), len, width))
            return DEFAULT;

        auto logIterations = ParallelRange::createArray<double>(len);
        PixelDictionary dictionary;
        std::vector arrays = {std::as_writable_bytes(std::span(logIterations))};
        if (levels > 0) {
            dictionary.references = ParallelRange::createArray<uint64_t>(len);
            dictionary.columns.resize(levels + 1);
            arrays.push_back(std::as_writable_bytes(std::span(dictionary.references)));
            for (std::vector<uint64_t> &column: dictionary.columns) {
                column = ParallelRange::createArray<uint64_t>(distinctPixels);
                arrays.push_back(std::as_writable_bytes(std::span(column)));
            }
        }
        if (!BytePlaneCodec::decode(planes, arrays, width))
            return DEFAULT;
        if (levels == 0)
            return RFFDynamicMapBinary{logZoom, period, logMaxIteration, std::move(logIterations), width, height};

        auto iterations = ParallelRange::createArray<itt::ptb>(len * levels);
        auto decIterations = ParallelRange::createArray<double>(len);
        if (!dictionary.restore(iterations, decIterations))
            return DEFAULT;
        return RFFDynamicMapBinary{logZoom,
                                   period,
                                   logMaxIteration,
                                   std::move(logIterations),
                                   width,
                                   height,
                                   HNREPeriodMat(std::move(rawMat), levels),
                                   std::move(iterations),
                                   std::move(decIterations)};
    }

} // namespace merutilm::rff2
