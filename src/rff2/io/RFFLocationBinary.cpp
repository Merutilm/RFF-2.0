//
// Created by Merutilm on 2025-06-25.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#include "RFFLocationBinary.hpp"

#include <utility>

#include "../app/IOUtilities.h"
#include "../calc/rff_math.hpp"
#include "../constants/FileConstants.hpp"
#include "../constants/FractalConstants.hpp"

namespace merutilm::rff2 {
    inline const RFFLocationBinary RFFLocationBinary::DEFAULT = RFFLocationBinary(
            0, "", "", 0, {}, Constants::Fractal::HNRE_INTERFERENCE_TOLERANCE_POWER);

    RFFLocationBinary::RFFLocationBinary(const double logZoom, std::string real, std::string imag,
                                         const double logMaxIteration, HNREPeriodMat hnrePeriodRequests,
                                         const uint8_t hnreInterferenceTolerancePower) :
        logZoom(logZoom), real(std::move(real)), imag(std::move(imag)), logMaxIteration(logMaxIteration),
        hnrePeriodRequests(std::move(hnrePeriodRequests)),
        hnreInterferenceTolerancePower(hnreInterferenceTolerancePower) {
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

        HNREPeriodMat hnrePeriodRequests;
        uint8_t hnreInterferenceTolerancePower = Constants::Fractal::HNRE_INTERFERENCE_TOLERANCE_POWER;
        if (version >= 11) {
            IOUtilities::readAndDecode(in, &len);
            std::vector<itt::ref> raw(HNREPeriodMat::offset(len));
            IOUtilities::readAndDecode(in, &raw);
            IOUtilities::readAndDecode(in, &hnreInterferenceTolerancePower);
            hnrePeriodRequests = HNREPeriodMat(std::move(raw), len);
        } else if (version >= 6) {
            IOUtilities::readAndDecode(in, &len);
            std::vector<itt::ref> periods(len);

            if (version < 7) {
                std::vector<itt::uint128_t> temp(len);
                IOUtilities::readAndDecode(in, &temp);
                for (uint64_t j = 0; j < len; ++j) {
                    periods[j] = static_cast<itt::ref>(temp[j]);
                }
            }else {
                IOUtilities::readAndDecode(in, &periods);
            }

            for (const itt::ref period: periods) {
                const size_t level = hnrePeriodRequests.appendNew();
                hnrePeriodRequests.getLevelPeriod(level).back() = period;
            }
            // the location is valid only if the level never goes down
            if (len > 0)
                hnreInterferenceTolerancePower = 0;
        }

        if (!hnrePeriodRequests.isNormalized()) {
            vkh::logger::log_err("Failed to load location! reason: invalid period matrix");
            return DEFAULT;
        }

        return RFFLocationBinary{lz, std::move(r), std::move(i), logMax, std::move(hnrePeriodRequests),
                                 hnreInterferenceTolerancePower};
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
        len = hnrePeriodRequests.levels();
        IOUtilities::encodeAndWrite(out, len);
        IOUtilities::encodeAndWrite(out, hnrePeriodRequests.getRaw());
        IOUtilities::encodeAndWrite(out, hnreInterferenceTolerancePower);
    }


} // namespace merutilm::rff2
