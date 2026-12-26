//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#pragma once

namespace merutilm::rff2 {
    /** The functions which change the speed of the animation. All of them are 0 at e = 0, and 1 at e = 1. */
    class Ease {
    public:
        static constexpr auto LINEAR = [](const float e) -> float { return e; };

        // starts slowly
        static constexpr auto IN_CUBIC = [](const float e) -> float { return e * e * e; };

        // stops slowly
        static constexpr auto OUT_CUBIC = [](const float e) -> float { return 1 - IN_CUBIC(1 - e); };

        static constexpr auto IN_OUT_CUBIC = [](const float e) -> float {
            return e < 0.5f ? IN_CUBIC(e * 2) / 2 : 1 - IN_CUBIC(2 - e * 2) / 2;
        };

        // passes the end a little, and returns to it
        static constexpr auto OUT_BACK = [](const float e) -> float {
            constexpr float OVERSHOOT = 1.70158f;
            const float r = e - 1;
            return 1 + r * r * ((OVERSHOOT + 1) * r + OVERSHOOT);
        };
    };
} // namespace merutilm::rff2
