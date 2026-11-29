//
// Created by Merutilm on 2025-06-25.
//

#include "RFFLocationBinary.hpp"

#include <utility>

#include "../app/IOUtilities.h"
#include "../calc/rff_math.hpp"
#include "../constants/FileConstants.hpp"

namespace merutilm::rff2 {
    inline const RFFLocationBinary RFFLocationBinary::DEFAULT = RFFLocationBinary(0, "", "", 0, {});

    RFFLocationBinary::RFFLocationBinary(const double logZoom, std::string real, std::string imag,
                                         const double logMaxIteration, std::vector<uint64_t> hnrePeriodRequests) :
        logZoom(logZoom), real(std::move(real)), imag(std::move(imag)), logMaxIteration(logMaxIteration),
        hnrePeriodRequests(std::move(hnrePeriodRequests)) {
        static_assert(RFFBinaryRequirements<RFFLocationBinary>);
    }


    RFFLocationBinary RFFLocationBinary::read(std::ifstream &in) {
        float v = 0;
        const uint32_t version = readVersion(in, reinterpret_cast<std::byte *>(&v));

        double lz;
        if (version == 0) {
            lz = v;
        } else {
            IOUtilities::readAndDecode(in, &lz);
        }

        double logMax(0);
        if (version <= 4) {
            uint64_t max64;
            IOUtilities::readAndDecode(in, &max64);
            logMax = rff_math::log10(static_cast<double>(max64));
        } else if (version <= 6){
            uint64_t mSize = 0;
            itt::uint128_t max128;
            IOUtilities::readAndDecode(in, &mSize);
            IOUtilities::readAndDecode(in, &max128);
            logMax = rff_math::log10(static_cast<double>(max128));
        }else {
            IOUtilities::readAndDecode(in, &logMax);
        }
        uint64_t len;
        IOUtilities::readAndDecode(in, &len);
        std::vector<char> re(len + 1);
        IOUtilities::readAndDecode(in, len, re.data());
        IOUtilities::readAndDecode(in, &len);
        std::vector<char> im(len + 1);
        IOUtilities::readAndDecode(in, len, im.data());

        re.push_back('\0');
        im.push_back('\0');

        std::string r = re.data();
        std::string i = im.data();

        std::vector<uint64_t> hnrePeriodRequests;
        if (version >= 6) {
            IOUtilities::readAndDecode(in, &len);
            hnrePeriodRequests.resize(len);

            if (version < 7) {
                std::vector<itt::uint128_t> temp(len);
                IOUtilities::readAndDecode(in, &temp);
                for (uint64_t j = 0; j < len; ++j) {
                    hnrePeriodRequests[j] = static_cast<uint64_t>(temp[j]);
                }
            }else {
                IOUtilities::readAndDecode(in, &hnrePeriodRequests);
            }
        }


        return RFFLocationBinary{lz, std::move(r), std::move(i), logMax, std::move(hnrePeriodRequests)};
    }


    void RFFLocationBinary::exportAsKeyframe(const std::filesystem::path &dir) const {
        exportFile(*this, IOUtilities::generateFilename(dir, Constants::File::EXT_LOCATION, nullptr));
    }


    void RFFLocationBinary::write(std::ofstream &out) const {
        uint64_t len = 0;
        IOUtilities::encodeAndWrite(out, logZoom);
        IOUtilities::encodeAndWrite(out, logMaxIteration);
        len = real.length();
        IOUtilities::encodeAndWrite(out, len);
        IOUtilities::encodeAndWrite(out, real.data(), real.length());
        len = imag.length();
        IOUtilities::encodeAndWrite(out, len);
        IOUtilities::encodeAndWrite(out, imag.data(), imag.length());
        len = hnrePeriodRequests.size();
        IOUtilities::encodeAndWrite(out, len);
        IOUtilities::encodeAndWrite(out, hnrePeriodRequests);
    }


} // namespace merutilm::rff2
