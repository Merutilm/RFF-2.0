//
// Created by Merutilm on 11/8/26.
//
#pragma once
namespace merutilm::rff2 {
    enum class RFFResult {
        SUCCESS = 0,
        UNDEFINED,
        ERROR_NULL,
        ERROR_LOCATE_OUTSIDE_NUCLEUS,
        ERROR_HNRE_FAILED,
        ERROR_LOCATE_FAILED,
        TERMINATED,
    };
}
