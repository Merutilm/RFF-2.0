//
// Created by Merutilm on 9/26/26.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#include "MB2Locator.hpp"

#include "aoml/AOMLLocator.hpp"
#include "stms/STMSLocator.hpp"

namespace merutilm::rff2 {

    MB2Locator::MB2Locator(const ParallelRenderState &state, const MB2RenderDataBase &data,
                           const ExpLocatorSettings &locSettings, FnListeners::FnLocatingMB2W &&fnLocatingMB2W) :
        state(state), reference(*data.getReference()), locSettings(locSettings),
        threads(data.fractalSettings.general.threads), fnLocatingMB2W(std::move(fnLocatingMB2W)) {}

    RFFResult MB2Locator::locate(MB2LocateResult &result) const {
        if (static_cast<complex<dex>>(reference.hnreHighestData().mbNucleusOff).max().is_zero())
            return RFFResults::ERROR_LOCATOR_ALREADY_NUCLEUS;

        AOMLLocator aomlLocator(state, reference, threads, fnLocatingMB2W);

        if (aomlLocator.prepare()) {
            vkh::logger::log("Locating the minibrot by AOML");
            const RFFResult r = aomlLocator.locate(result);
            if (r == RFFResults::SUCCESS || r == RFFResults::CANCELLED)
                return r;

            vkh::logger::log("AOML failed ({}), locating from the start again", r.message);
        }

        vkh::logger::log("Locating the minibrot by STMS");
        return STMSLocator(state, reference, locSettings, threads, fnLocatingMB2W).locate(result);
    }
} // namespace merutilm::rff2
