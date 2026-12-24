//
// Created by Merutilm on 2025-05-28.
// Modified by Claude Opus 5.6 on 2026-12-24.
//

#include "ShdPalettePresets.hpp"

#include <algorithm>
#include <array>
#include <glm/glm.hpp>

#include "../../../util/ColorUtils.h"
#include "../../../util/PaletteGenerator.hpp"

namespace merutilm::rff2::ShdPalettePresets {
#define PI static_cast<float>(M_PI)
    namespace {
        using enum ShdGradientInterpolation;
        using enum ShdGradientColorSpace;

        ShdPaletteGradient createGradient(std::vector<ShdGradientKey> keys, const ShdGradientColorSpace colorSpace = OKLAB) {
            return {.keys = std::move(keys), .colorSpace = colorSpace};
        }

        ShdPaletteGradient createAuroraGradient() {
            return createGradient({{.position = 0, .color = {0.020f, 0.039f, 0.141f, 1}},
                                   {.position = 0.3f, .color = {0.043f, 0.227f, 0.369f, 1}},
                                   {.position = 0.5f, .color = {0.071f, 0.710f, 0.651f, 1}},
                                   {.position = 0.62f, .color = {0.784f, 1.000f, 0.941f, 1}},
                                   {.position = 0.75f, .color = {0.110f, 0.498f, 0.612f, 1}},
                                   {.position = 0.9f, .color = {0.039f, 0.110f, 0.282f, 1}}});
        }

        ShdPaletteGradient createSedimentGradient() {
            return createGradient({{.position = 0, .color = {0.541f, 0.353f, 0.204f, 1}, .interpolation = SMOOTH},
                                   {.position = 0.2f, .color = {0.780f, 0.604f, 0.384f, 1}, .interpolation = STEP},
                                   {.position = 0.32f, .color = {0.435f, 0.263f, 0.149f, 1}, .interpolation = SMOOTH},
                                   {.position = 0.55f, .color = {0.886f, 0.765f, 0.569f, 1}, .interpolation = STEP},
                                   {.position = 0.68f, .color = {0.627f, 0.416f, 0.243f, 1}, .interpolation = SMOOTH},
                                   {.position = 0.86f, .color = {0.353f, 0.208f, 0.125f, 1}, .interpolation = SMOOTH}});
        }

        ShdPaletteGradient createSpectrumGradient() {
            return createGradient({{.position = 0, .color = {0.910f, 0.078f, 0.086f, 1}},
                                   {.position = 0.17f, .color = {1.000f, 0.647f, 0.000f, 1}},
                                   {.position = 0.33f, .color = {0.980f, 0.922f, 0.212f, 1}},
                                   {.position = 0.5f, .color = {0.475f, 0.765f, 0.078f, 1}},
                                   {.position = 0.67f, .color = {0.282f, 0.490f, 0.906f, 1}},
                                   {.position = 0.84f, .color = {0.478f, 0.212f, 0.784f, 1}}});
        }

        ShdPaletteGradient createMarbleGradient() {
            return createGradient({{.position = 0, .color = {0.560f, 0.545f, 0.520f, 1}},
                                   {.position = 0.35f, .color = {0.660f, 0.645f, 0.615f, 1}},
                                   {.position = 0.48f, .color = {0.480f, 0.465f, 0.440f, 1}},
                                   {.position = 0.5f, .color = {0.130f, 0.120f, 0.115f, 1}, .interpolation = STEP},
                                   {.position = 0.52f, .color = {0.430f, 0.415f, 0.395f, 1}},
                                   {.position = 0.8f, .color = {0.720f, 0.705f, 0.675f, 1}}});
        }

        ShdPaletteGradient createEmberGradient() {
            return createGradient({{.position = 0, .color = {0.031f, 0.008f, 0.039f, 1}},
                                   {.position = 0.25f, .color = {0.353f, 0.059f, 0.078f, 1}},
                                   {.position = 0.45f, .color = {0.847f, 0.282f, 0.102f, 1}},
                                   {.position = 0.6f, .color = {1.000f, 0.784f, 0.353f, 1}},
                                   {.position = 0.7f, .color = {1.000f, 0.957f, 0.816f, 1}},
                                   {.position = 0.85f, .color = {0.478f, 0.165f, 0.118f, 1}}});
        }

        /** Each color shines on the dark background, like a neon tube. */
        ShdPaletteGradient createNeonRainbowGradient() {
            constexpr std::array<glm::vec3, 6> COLORS = {{{1.00f, 0.05f, 0.55f},
                                                          {1.00f, 0.40f, 0.00f},
                                                          {0.95f, 1.00f, 0.00f},
                                                          {0.00f, 1.00f, 0.35f},
                                                          {0.00f, 0.70f, 1.00f},
                                                          {0.55f, 0.10f, 1.00f}}};
            constexpr float BACKGROUND = 0.03f; // the ratio of the color
            constexpr float CORE = 0.8f; // the ratio of white
            std::vector<ShdGradientKey> keys;
            for (size_t i = 0; i < COLORS.size(); ++i) {
                const glm::vec3 &color = COLORS[i];
                const auto add = [&](const float position, const glm::vec3 &c) {
                    keys.push_back({.position = (static_cast<float>(i) + position) / static_cast<float>(COLORS.size()),
                                    .color = glm::vec4(c, 1)});
                };
                add(0, color * BACKGROUND);
                add(0.3f, color);
                add(0.5f, glm::mix(color, glm::vec3(1), CORE));
                add(0.7f, color);
            }
            return createGradient(std::move(keys));
        }

        /**
         * Generates the colors of all levels.
         * @param cycles how many times the lowest level is repeated in the image, if the automatic interval is used
         */
        ShdPaletteSettings createPalette(const std::vector<ShdPaletteLevel> &levels, const float iterationInterval,
                                         const double cycles) {
            ShdPaletteSettings p = {};
            p.levels = levels;
            for (ShdPaletteLevel &level: p.levels) {
                const auto colors = PaletteGenerator::createColors(level);
                level.colorOffset = static_cast<uint32_t>(p.colors.size());
                p.colors.insert(p.colors.end(), colors.begin(), colors.end());
            }
            p.iterationInterval = iterationInterval;
            p.autoIntervalCycles = cycles;
            p.interiorColor = glm::vec4{0, 0, 0, 1};
            p.iterationColoring = ShdIterationColoringMethod::LINEAR;
            p.singleIterationColoring = ShdPalSingleIterationColoringMethod::NORMAL;
            return p;
        }
    } // namespace

    std::string Classic1::getName() const {
        return "Classic 1";
    }

    ShdPaletteSettings Classic1::genPalette() const {
        ShdPaletteSettings p = {};
        for (uint8_t cnt = 0; cnt < 200; ++cnt) {
            const float i = PI * cnt / 100;
            const float r = 0.5f + 0.5f * std::sin(i - 2);
            const float g = 0.5f + 0.5f * std::sin(i - 1.3f);
            const float b = 0.5f + 0.5f * std::sin(i - 0.6f);
            p.colors.emplace_back(r, g, b, 1);
        }
        p.iterationInterval = 250;
        p.offsetRatio = 0;
        p.interiorColor = glm::vec4{0, 0, 0, 1};
        p.iterationColoring = ShdIterationColoringMethod::LINEAR;
        p.singleIterationColoring = ShdPalSingleIterationColoringMethod::NORMAL;
        return p;
    }

    std::string Classic2::getName() const {
        return "Classic 2";
    }

    ShdPaletteSettings Classic2::genPalette() const {
        ShdPaletteSettings p = {};
        for (uint8_t cnt = 0; cnt < 200; ++cnt) {
            const float i = PI * cnt / 100;
            const float r = 0.5f + 0.5f * std::sin(i - 2);
            const float g = 0.5f + 0.5f * std::sin(i - 0.6f);
            const float b = 0.5f + 0.5f * std::sin(i - 1.3f);
            p.colors.emplace_back(r, g, b, 1);
        }
        p.iterationInterval = 250;
        p.offsetRatio = 0;
        p.iterationColoring = ShdIterationColoringMethod::LINEAR;
        p.interiorColor = glm::vec4{0, 0, 0, 1};
        p.singleIterationColoring = ShdPalSingleIterationColoringMethod::NORMAL;
        return p;
    }

    std::string Azure::getName() const {
        return "Azure";
    }

    ShdPaletteSettings Azure::genPalette() const {
        ShdPaletteSettings p = {};
        for (uint8_t cnt = 0; cnt < 200; ++cnt) {
            const float i = PI * cnt / 100;
            const float r = 0.5f + 0.5f * std::sin(1.5f * std::sin(i) - 0.5f);
            const float g = 0.5f + 0.5f * std::sin(1.5f * std::sin(i));
            const float b = 0.5f + 0.5f * std::sin(1.5f * std::sin(i) + 0.5f);
            p.colors.emplace_back(r, g, b, 1);
        }
        p.iterationInterval = 300;
        p.offsetRatio = 0.7f;
        p.iterationColoring = ShdIterationColoringMethod::LINEAR;
        p.interiorColor = glm::vec4{0, 0, 0, 1};
        p.singleIterationColoring = ShdPalSingleIterationColoringMethod::NORMAL;
        return p;
    }

    std::string Cinematic::getName() const {
        return "Cinematic";
    }

    ShdPaletteSettings Cinematic::genPalette() const {
        ShdPaletteSettings p = {};
        for (uint8_t cnt = 0; cnt < 200; ++cnt) {
            const float i = PI * cnt / 100;
            float v = 0.5f + 0.5f * std::sin(i);
            glm::vec4 c{v, v, v, 1};
            c = ColorUtils::forEachExceptAlpha(c, glm::vec4{1.000000f, 0.647058f, 0.000000f, 1.000000f},
                                     [v](const float e, const float ta) { return e * (1 - v * 0.3f) + ta * v * 0.3f; });
            p.colors.push_back(c);
        }
        p.iterationInterval = 100;
        p.offsetRatio = 0.7f;
        p.iterationColoring = ShdIterationColoringMethod::LINEAR;
        p.interiorColor = glm::vec4{0, 0, 0, 1};
        p.singleIterationColoring = ShdPalSingleIterationColoringMethod::NORMAL;
        return p;
    }

    std::string Desert::getName() const {
        return "Desert";
    }

    ShdPaletteSettings Desert::genPalette() const {
        ShdPaletteSettings p = {};
        for (uint8_t cnt = 0; cnt < 200; ++cnt) {
            const float i = PI * cnt / 100;
            glm::vec4 c = {0.75f, 0.5f, 0.25f, 1};
            p.colors.emplace_back(ColorUtils::lerp(c, glm::vec4{1, 1, 1, 1}, -0.3f + 0.3f * std::cos(i)));
        }
        p.iterationInterval = 250;
        p.offsetRatio = 0.7f;
        p.iterationColoring = ShdIterationColoringMethod::LINEAR;
        p.interiorColor = glm::vec4{0, 0, 0, 1};
        p.singleIterationColoring = ShdPalSingleIterationColoringMethod::NORMAL;
        return p;
    }

    std::string Flame::getName() const {
        return "Flame";
    }

    ShdPaletteSettings Flame::genPalette() const {
        ShdPaletteSettings p = {};
        for (uint8_t cnt = 0; cnt < 200; ++cnt) {
            const float i = PI * cnt / 100;
            const float r = 0.5f + 0.5f * std::sin(1.5f * std::sin(i) + 0.5f);
            const float g = 0.5f + 0.5f * std::sin(1.5f * std::sin(i));
            const float b = 0.5f + 0.5f * std::sin(1.5f * std::sin(i) - 0.5f);
            p.colors.emplace_back(r, g, b, 1);
        }
        p.iterationInterval = 300;
        p.offsetRatio = 0.7f;
        p.iterationColoring = ShdIterationColoringMethod::LINEAR;
        p.interiorColor = glm::vec4{0, 0, 0, 1};
        p.singleIterationColoring = ShdPalSingleIterationColoringMethod::NORMAL;
        return p;
    }


    std::string LongRandom64::getName() const {
        return "Long Random 64";
    }

    ShdPaletteSettings LongRandom64::genPalette() const {
        auto p = ShdPaletteSettings();
        p.colors.reserve(64);

        for (int i = 0; i < 64; ++i) {
            p.colors.push_back(ColorUtils::random());
        }

        p.iterationInterval = 1;


        const ShdPaletteSettings p1 = p;
        constexpr uint64_t r1 = 100;

        p.colors.clear();
        p.colors.reserve(p1.colors.size() * r1);

        for (uint64_t i = 0; i < p1.colors.size() * r1; i++) {
            const float irv = static_cast<float>(i) / static_cast<float>(r1);
            const glm::vec4 c2 = p1.getMidColor(irv / static_cast<float>(p1.colors.size()));
            const glm::vec4 cr = ColorUtils::random();

            p.colors.push_back(ColorUtils::forEachExceptAlpha(c2, cr, [](const float c, const float t) { return c + t / 6; }));
        }

        const ShdPaletteSettings p2 = p;
        constexpr uint64_t r2 = 100;
        p.colors.clear();
        p.colors.reserve(p2.colors.size() * r2);

        for (uint64_t i = 0; i < p2.colors.size() * r2; i++) {
            const float irv = static_cast<float>(i) / static_cast<float>(r2);

            glm::vec4 c2 = p2.getMidColor(irv / static_cast<float>(p2.colors.size()));
            const float v = (c2.r + c2.g + c2.b) / 3;
            const float o = 0.5f + 0.5f * std::sin(std::fmod(irv, 1.0f) * 150.0f);

            p.colors.push_back(ColorUtils::forEachExceptAlpha(c2, [v, o](const float c) {
                return std::lerp(c, v / (1 + rff_random::random_f() * 2.0f), o);
            }));
        }


        p.iterationInterval = 18000000.0f;
        p.offsetRatio = 0;
        p.iterationColoring = ShdIterationColoringMethod::LINEAR;
        p.interiorColor = glm::vec4{0, 0, 0, 1};
        p.singleIterationColoring = ShdPalSingleIterationColoringMethod::NORMAL;
        return p;
    }

    std::string LongRainbow7::getName() const {
        return "Long Rainbow 7";
    }

    ShdPaletteSettings LongRainbow7::genPalette() const {
        auto p = ShdPaletteSettings();
        p.colors.reserve(7);
        p.colors.push_back(glm::vec4{0.909803f, 0.078431f, 0.086274f, 1.000000f});
        p.colors.push_back(glm::vec4{1.000000f, 0.647058f, 0.000000f, 1.000000f});
        p.colors.push_back(glm::vec4{0.980392f, 0.921568f, 0.211764f, 1.000000f});
        p.colors.push_back(glm::vec4{0.474509f, 0.764705f, 0.078431f, 1.000000f});
        p.colors.push_back(glm::vec4{0.282352f, 0.490196f, 0.905882f, 1.000000f});
        p.colors.push_back(glm::vec4{0.294117f, 0.211764f, 0.615686f, 1.000000f});
        p.colors.push_back(glm::vec4{0.439215f, 0.211764f, 0.615686f, 1.000000f});

        p.iterationInterval = 1;


        const ShdPaletteSettings p1 = p;
        constexpr uint64_t r1 = 100;

        p.colors.clear();
        p.colors.reserve(p1.colors.size() * r1);

        for (uint64_t i = 0; i < p1.colors.size() * r1; i++) {
            const float irv = static_cast<float>(i) / static_cast<float>(r1);
            const glm::vec4 c2 = p1.getMidColor(irv / static_cast<float>(p1.colors.size()));
            const glm::vec4 cr = ColorUtils::random();

            p.colors.push_back(ColorUtils::forEachExceptAlpha(c2, cr, [](const float c, const float t) { return c + t / 6; }));
        }

        const ShdPaletteSettings p2 = p;
        constexpr uint64_t r2 = 100;
        p.colors.clear();
        p.colors.reserve(p2.colors.size() * r2);

        for (uint64_t i = 0; i < p2.colors.size() * r2; i++) {
            const float irv = static_cast<float>(i) / static_cast<float>(r2);

            glm::vec4 c2 = p2.getMidColor(irv / static_cast<float>(p2.colors.size()));
            const float v = (c2.r + c2.g + c2.b) / 3;
            const float o = 0.5f + 0.5f * std::sin(std::fmod(irv, 1.0f) * 150.0f);

            p.colors.push_back(ColorUtils::forEachExceptAlpha(c2, [v, o](const float c) {
                return std::lerp(c, v / (1 + rff_random::random_f() * 2.0f), o);
            }));
        }


        p.iterationInterval = 2000000.0f;
        p.interiorColor = glm::vec4{0, 0, 0, 1};
        p.offsetRatio = 0.55f;
        p.iterationColoring = ShdIterationColoringMethod::LINEAR;
        p.singleIterationColoring = ShdPalSingleIterationColoringMethod::NORMAL;
        return p;
    }

    std::string Rainbow::getName() const {
        return "Rainbow";
    }

    ShdPaletteSettings Rainbow::genPalette() const {
        auto p = ShdPaletteSettings();
        p.colors.reserve(7);

        p.colors.push_back(glm::vec4{0.909803f, 0.078431f, 0.086274f, 1.000000f});
        p.colors.push_back(glm::vec4{1.000000f, 0.647058f, 0.000000f, 1.000000f});
        p.colors.push_back(glm::vec4{0.980392f, 0.921568f, 0.211764f, 1.000000f});
        p.colors.push_back(glm::vec4{0.474509f, 0.764705f, 0.078431f, 1.000000f});
        p.colors.push_back(glm::vec4{0.282352f, 0.490196f, 0.905882f, 1.000000f});
        p.colors.push_back(glm::vec4{0.294117f, 0.211764f, 0.615686f, 1.000000f});
        p.colors.push_back(glm::vec4{0.439215f, 0.211764f, 0.615686f, 1.000000f});
        p.iterationInterval = 300;
        p.offsetRatio = 0;
        p.iterationColoring = ShdIterationColoringMethod::LINEAR;
        p.interiorColor = glm::vec4{0, 0, 0, 1};
        p.singleIterationColoring = ShdPalSingleIterationColoringMethod::NORMAL;
        return p;
    }

    std::string Aurora::getName() const {
        return "Aurora";
    }

    ShdPaletteSettings Aurora::genPalette() const {
        return createPalette({{.source = ShdPaletteColorSource::GRADIENT,
                 .gradient = createAuroraGradient()},
                {.periodMultiplier = 12,
                 .opacity = 0.35f,
                 .animationRatio = 0.5f,
                 .source = ShdPaletteColorSource::GRADIENT,
                 .gradient = createGradient({{.position = 0, .color = {0.098f, 0.902f, 0.627f, 1}},
                                            {.position = 0.3f, .color = {0.153f, 0.690f, 1.000f, 1}},
                                            {.position = 0.55f, .color = {0.643f, 0.361f, 1.000f, 1}},
                                            {.position = 0.8f, .color = {1.000f, 0.361f, 0.659f, 1}}}, HSV)}},
                             300, 12);
    }

    std::string Marble::getName() const {
        return "Marble";
    }

    ShdPaletteSettings Marble::genPalette() const {
        return createPalette({{.source = ShdPaletteColorSource::GRADIENT,
                 .gradient = createMarbleGradient()},
                {.periodMultiplier = 8,
                 .opacity = 0.4f,
                 .source = ShdPaletteColorSource::GRADIENT,
                 .gradient = createGradient({{.position = 0, .color = {0.969f, 0.890f, 0.757f, 1}},
                                            {.position = 0.3f, .color = {0.788f, 0.561f, 0.353f, 1}},
                                            {.position = 0.6f, .color = {0.260f, 0.220f, 0.215f, 1}},
                                            {.position = 0.85f, .color = {0.722f, 0.627f, 0.541f, 1}}})}},
                             250, 8);
    }

    std::string Neon::getName() const {
        return "Neon";
    }

    ShdPaletteSettings Neon::genPalette() const {
        return createPalette({{.source = ShdPaletteColorSource::GRADIENT,
                 .gradient = createGradient({{.position = 0, .color = {0.020f, 0.016f, 0.047f, 1}},
                                            {.position = 0.4f, .color = {0.047f, 0.039f, 0.118f, 1}, .interpolation = SMOOTH},
                                            {.position = 0.5f, .color = {0.957f, 0.957f, 1.000f, 1}, .interpolation = SMOOTH},
                                            {.position = 0.6f, .color = {0.047f, 0.039f, 0.118f, 1}},
                                            {.position = 0.8f, .color = {0.086f, 0.071f, 0.180f, 1}}})},
                {.periodMultiplier = 10,
                 .opacity = 0.3f,
                 .source = ShdPaletteColorSource::GRADIENT,
                 .gradient = createGradient({{.position = 0, .color = {1.000f, 0.176f, 0.435f, 1}},
                                            {.position = 0.2f, .color = {1.000f, 0.604f, 0.122f, 1}},
                                            {.position = 0.4f, .color = {0.910f, 1.000f, 0.227f, 1}},
                                            {.position = 0.6f, .color = {0.125f, 1.000f, 0.627f, 1}},
                                            {.position = 0.8f, .color = {0.184f, 0.549f, 1.000f, 1}},
                                            {.position = 0.92f, .color = {0.714f, 0.235f, 1.000f, 1}}})}},
                             250, 20);
    }

    std::string NeonRainbow::getName() const {
        return "Neon Rainbow";
    }

    ShdPaletteSettings NeonRainbow::genPalette() const {
        return createPalette({{.powerBase = 12,
                 .powerCount = 5,
                 .opacity = 0.3f,
                 .source = ShdPaletteColorSource::GRADIENT,
                 .gradient = createNeonRainbowGradient()}},
                             1500, 4);
    }

    std::string Sediment::getName() const {
        return "Sediment";
    }

    ShdPaletteSettings Sediment::genPalette() const {
        return createPalette({{.source = ShdPaletteColorSource::GRADIENT,
                 .gradient = createSedimentGradient()},
                {.periodMultiplier = 6,
                 .opacity = 0.35f,
                 .source = ShdPaletteColorSource::GRADIENT,
                 .gradient = createGradient({{.position = 0, .color = {1.000f, 1.000f, 1.000f, 1}},
                                            {.position = 0.4f, .color = {0.851f, 0.788f, 0.722f, 1}},
                                            {.position = 0.7f, .color = {0.549f, 0.478f, 0.424f, 1}}})},
                {.periodMultiplier = 10,
                 .opacity = 0.2f,
                 .source = ShdPaletteColorSource::GRADIENT,
                 .gradient = createGradient({{.position = 0, .color = {0.847f, 0.627f, 0.376f, 1}},
                                            {.position = 0.35f, .color = {0.604f, 0.373f, 0.416f, 1}},
                                            {.position = 0.7f, .color = {0.373f, 0.525f, 0.627f, 1}}})}},
                             250, 30);
    }

    std::string RecursiveEmber::getName() const {
        return "Recursive Ember";
    }

    ShdPaletteSettings RecursiveEmber::genPalette() const {
        return createPalette({{.powerBase = 4,
                 .powerCount = 9,
                 .opacity = 0.5f,
                 .source = ShdPaletteColorSource::GRADIENT,
                 .gradient = createEmberGradient()}},
                             200, 16);
    }

    std::string RecursiveSpectrum::getName() const {
        return "Recursive Spectrum";
    }

    ShdPaletteSettings RecursiveSpectrum::genPalette() const {
        return createPalette({{.powerBase = 6,
                 .powerCount = 7,
                 .opacity = 0.5f,
                 .source = ShdPaletteColorSource::GRADIENT,
                 .gradient = createSpectrumGradient()}},
                             300, 12);
    }

    std::string LongStrata::getName() const {
        return "Long Strata";
    }

    bool LongStrata::isIntervalFixed() const {
        return true;
    }

    ShdPaletteSettings LongStrata::genPalette() const {
        ShdPaletteSettings p = LongRandom64().genPalette();
        const std::array<ShdPaletteLevel, 5> levels = {{{.periodMultiplier = 300,
                                                         .powerBase = 300,
                                                         .powerCount = 2,
                                                         .opacity = 0.5f,
                                                         .animationRatio = 10,
                                                         .source = ShdPaletteColorSource::GRADIENT,
                                                         .gradient = createNeonRainbowGradient()},
                                                        {.periodMultiplier = 300,
                                                         .powerBase = 1000,
                                                         .powerCount = 1,
                                                         .opacity = 0.5f,
                                                         .animationRatio = 10,
                                                         .source = ShdPaletteColorSource::GRADIENT,
                                                         .gradient = createEmberGradient()},
                                                        {.periodMultiplier = 1000,
                                                         .powerBase = 1000,
                                                         .powerCount = 1,
                                                         .opacity = 0.5f,
                                                         .animationRatio = 10,
                                                         .source = ShdPaletteColorSource::GRADIENT,
                                                         .gradient = createSedimentGradient()},
                                                        {.periodMultiplier = 1000,
                                                         .powerBase = 1000,
                                                         .powerCount = 1,
                                                         .opacity = 0.5f,
                                                         .animationRatio = 10,
                                                         .source = ShdPaletteColorSource::GRADIENT,
                                                         .gradient = createAuroraGradient()},
                                                        {.periodMultiplier = 1000,
                                                         .powerBase = 1000,
                                                         .powerCount = 21,
                                                         .opacity = 0.5f,
                                                         .animationRatio = 10,
                                                         .source = ShdPaletteColorSource::GRADIENT,
                                                         .gradient = createMarbleGradient()}}};
        for (const ShdPaletteLevel &level: levels) {
            p.insertLevel(p.levels.size(), level, PaletteGenerator::createColors(level));
        }
        p.animationSpeed = 90;
        return p;
    }
}
