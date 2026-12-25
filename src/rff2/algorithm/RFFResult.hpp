//
// Created by Merutilm on 11/8/26.
// Modified by Claude Opus 5.6 on 2026-12-23.
//
#pragma once
namespace merutilm::rff2 {
    struct RFFResult {
        uint32_t code;
        const char * message;

        [[nodiscard]] bool operator==(const RFFResult & other) const {
            return code == other.code;
        }
    };

    namespace RFFResults {

        //default states
        static constexpr RFFResult SUCCESS = {.code = 0x0000, .message = "success"};
        static constexpr RFFResult CANCELLED {.code = 0x0001, .message = "cancelled by user"};
        static constexpr RFFResult UNDEFINED = {.code = 0x0002, .message = "undefined"};

        //specific errors
        static constexpr RFFResult ERROR_NULL {.code = 0x0100, .message = "null input"};
        static constexpr RFFResult ERROR_NOT_IMPLEMENTED {.code = 0x0101, .message = "not implemented"};
        static constexpr RFFResult ERROR_LOCATOR_ALREADY_NUCLEUS {.code = 0x0102, .message = "already nucleus"};
        static constexpr RFFResult ERROR_LOCATOR_Z_ESCAPED {.code = 0x0103, .message = "z escaped"};
        static constexpr RFFResult ERROR_LOCATOR_NUCLEUS_NOT_FOUND {.code = 0x0104, .message = "not found"};
        static constexpr RFFResult ERROR_LOCATOR_NUCLEUS_OUT_OF_SCREEN {.code = 0x0105, .message = "the located minibrot is out of the screen"};
    };
}
