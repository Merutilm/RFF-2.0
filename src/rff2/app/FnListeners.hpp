//
// Created by Merutilm on 9/14/26.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include "../calc/iteration_types.hpp"
#include <type_traits>

namespace merutilm::rff2::FnListeners {


    using FnRefCalcW = std::function<void(dex)>;
    template<typename F>
    concept FnRefCalc = std::is_convertible_v<F, FnRefCalcW>;

    using FnCreatingTableW = std::function<void(float)>;
    template<typename F>
    concept FnCreatingTable = std::is_convertible_v<F, FnCreatingTableW>;

    using FnLocatingMB2W = std::function<void(float)>;
    template<typename F>
    concept FnLocatingMB2 = std::is_convertible_v<F, FnLocatingMB2W>;

} // namespace merutilm::rff2::FnListeners
