//
// Created by Merutilm on 12/19/26.
//

#pragma once
#include <srpc-module/DataView.hpp>

#include "iteration_types.hpp"

namespace merutilm::rff2 {
    using ReferenceCompressionUnit = SRPC::Unit<itt::ref>;
    using PulledMPACompressionUnit = SRPC::Unit<itt::ref>;

    using ReferenceCompressor = std::vector<ReferenceCompressionUnit>;
    using PulledMPACompressor = std::vector<PulledMPACompressionUnit>;
}