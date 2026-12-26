//
// Created by Merutilm on 2025-05-08.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#ifndef GLM_ENABLE_EXPERIMENTAL
#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/glm.hpp>
#include <glm/gtc/color_space.hpp>
#include <glm/gtx/color_space.hpp>
#include "../calc/rff_math.hpp"
#include "../calc/rff_random.hpp"

namespace merutilm::rff2 {
    struct ColorUtils {
        ColorUtils() = delete;

        static glm::vec4 random();

        /** @param rgb 0xRRGGBB */
        static glm::vec4 fromHex(uint32_t rgb);

        template<typename F> requires std::is_invocable_r_v<float, F, float>
        static glm::vec4 forEachExceptAlpha(const glm::vec4 &src, F &&func);

        template<typename F> requires std::is_invocable_r_v<float, F, float, float>
        static glm::vec4 forEachExceptAlpha(const glm::vec4 &src, const glm::vec4 &target, F &&func);

        static glm::vec4 lerp(const glm::vec4 &a, const glm::vec4 &b, float rat);

        /** The brightness of Oklab is similar to the perceived one, so the middle of two colors is not dull. */
        static glm::vec3 toOklab(const glm::vec3 &srgb);

        static glm::vec3 fromOklab(const glm::vec3 &oklab);

        /** Interpolates in HSV. The shorter way is used for the hue, and the hue of the gray is ignored. */
        static glm::vec3 lerpHsv(const glm::vec3 &a, const glm::vec3 &b, float rat);
    };

    inline glm::vec4 ColorUtils::random() {
        return glm::vec4{rff_random::random_f(), rff_random::random_f(), rff_random::random_f(), 1};
    }

    inline glm::vec4 ColorUtils::fromHex(const uint32_t rgb) {
        return glm::vec4{(rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, 0xFF} / 255.0f;
    }

    template<typename F> requires std::is_invocable_r_v<float, F, float>
    glm::vec4 ColorUtils::forEachExceptAlpha(const glm::vec4 &src, F &&func) {
        return glm::vec4{func(src.r), func(src.g), func(src.b), src.a};
    }

    template<typename F> requires std::is_invocable_r_v<float, F, float, float>
    glm::vec4 ColorUtils::forEachExceptAlpha(const glm::vec4 &src, const glm::vec4 &target, F &&func) {
        return glm::vec4{func(src.r, target.r), func(src.g, target.g), func(src.b, target.b), src.a};
    }


    inline glm::vec4 ColorUtils::lerp(const glm::vec4 &a, const glm::vec4 &b, const float rat) {
        return glm::vec4{
            a.r + (b.r - a.r) * rat,
            a.g + (b.g - a.g) * rat,
            a.b + (b.b - a.b) * rat,
            1
        };
    }

    inline glm::vec3 ColorUtils::toOklab(const glm::vec3 &srgb) {
        const glm::vec3 c = glm::convertSRGBToLinear(glm::max(srgb, 0.0f));
        const float l = std::cbrt(0.4122214708f * c.r + 0.5363325363f * c.g + 0.0514459929f * c.b);
        const float m = std::cbrt(0.2119034982f * c.r + 0.6806995451f * c.g + 0.1073969566f * c.b);
        const float s = std::cbrt(0.0883024619f * c.r + 0.2817188376f * c.g + 0.6299787005f * c.b);
        return {0.2104542553f * l + 0.7936177850f * m - 0.0040720468f * s,
                1.9779984951f * l - 2.4285922050f * m + 0.4505937099f * s,
                0.0259040371f * l + 0.7827717662f * m - 0.8086757660f * s};
    }

    inline glm::vec3 ColorUtils::fromOklab(const glm::vec3 &oklab) {
        const auto cube = [](const float v) { return v * v * v; };
        const float l = cube(oklab.x + 0.3963377774f * oklab.y + 0.2158037573f * oklab.z);
        const float m = cube(oklab.x - 0.1055613458f * oklab.y - 0.0638541728f * oklab.z);
        const float s = cube(oklab.x - 0.0894841775f * oklab.y - 1.2914855480f * oklab.z);
        const glm::vec3 linear = {4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s,
                                  -1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s,
                                  -0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s};
        return glm::convertLinearToSRGB(glm::clamp(linear, 0.0f, 1.0f));
    }

    inline glm::vec3 ColorUtils::lerpHsv(const glm::vec3 &a, const glm::vec3 &b, const float rat) {
        constexpr float MIN_SATURATION = 1e-4f;
        glm::vec3 ha = glm::hsvColor(a);
        glm::vec3 hb = glm::hsvColor(b);
        if (ha.y < MIN_SATURATION)
            ha.x = hb.x;
        if (hb.y < MIN_SATURATION)
            hb.x = ha.x;
        hb.x -= 360 * std::round((hb.x - ha.x) / 360);
        glm::vec3 result = glm::mix(ha, hb, rat);
        result.x -= 360 * std::floor(result.x / 360);
        return glm::rgbColor(result);
    }
}
