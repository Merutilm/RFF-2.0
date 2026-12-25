//
// Created by Merutilm on 2025-05-16.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include "../data/MB2RenderData.hpp"
#include "../parallel/ParallelRenderState.h"
#include "../settings/ExpLocatorSettings.hpp"
#include "MB2LocateResult.hpp"

namespace merutilm::rff2 {

    /** Selects the algorithm to find the Minibrot : AOMLLocator if it is much faster, STMSLocator otherwise. */
    class MB2Locator {
        const ParallelRenderState &state;
        const ReferenceDataBase &reference;
        const ExpLocatorSettings locSettings;
        const uint32_t threads;
        const FnListeners::FnLocatingMB2W fnLocatingMB2W;

    public:
        explicit MB2Locator(const ParallelRenderState &state, const MB2RenderDataBase &data,
                            const ExpLocatorSettings &locSettings, FnListeners::FnLocatingMB2W &&fnLocatingMB2W);

        [[nodiscard]] RFFResult locate(MB2LocateResult &result) const;
    };
} // namespace merutilm::rff2
