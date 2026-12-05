//
// Created by Merutilm on 12/5/26.
//

#pragma once
#include "../calc/fixed_point_complex.hpp"
namespace merutilm::rff2 {

    struct HNREFullTransform {
        fixed_point_complex dzTransform;
        fixed_point_complex dcTransform;
        fixed_point_complex hnreHighestC;
    };
}