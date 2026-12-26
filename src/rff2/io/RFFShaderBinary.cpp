//
// Created by Merutilm on 9/27/26.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#include "RFFShaderBinary.hpp"

#include "../preset/shader/bloom/ShdBloomPresets.hpp"
#include "../preset/shader/color/ShdColorPresets.hpp"
#include "../preset/shader/fog/ShdFogPresets.hpp"
#include "../preset/shader/palette/ShdLegacyPalettePresets.hpp"
#include "../preset/shader/stripe/ShdStripePresets.hpp"
#include "../preset/shader/surface/ShdSurfacePresets.hpp"
#include "vulkan-helper/base/vkh.hpp"

namespace merutilm::rff2 {

    const RFFShaderBinary RFFShaderBinary::DEFAULT =
            RFFShaderBinary{ShaderSettings{.palette =
                                                   ShdLegacyPalettePresets(ShdLegacyPalettePresets::Type::LONG_RANDOM_64)
                                                           .genPalette(),
                                           .stripe = ShdStripePresets(ShdStripePresets::Type::DISABLED).genStripe(),
                                           .surface = ShdSurfacePresets(ShdSurfacePresets::Type::DISABLED).genSurface(),
                                           .color = ShdColorPresets(ShdColorPresets::Type::DISABLED).genColor(),
                                           .fog = ShdFogPresets(ShdFogPresets::Type::DISABLED).genFog(),
                                           .bloom = ShdBloomPresets(ShdBloomPresets::Type::DISABLED).genBloom(),
                                           .noiseReduction = {true, 2, 0.1f},
                                           .fractal3D = {false, 85, 0, 1, 0, 10.f}

            }};

    RFFShaderBinary::RFFShaderBinary(ShaderSettings shaderSettings) : shaderSettings(std::move(shaderSettings)) {
        static_assert(RFFBinaryRequirements<RFFShaderBinary>);
    }

    RFFShaderBinary RFFShaderBinary::read(std::ifstream &in) {

        const uint32_t version = readVersion(in);
        assert(version > 0);

        ShaderSettings shaderSettings;

        readPaletteSettings(in, shaderSettings.palette, version);
        readStripeSettings(in, shaderSettings.stripe, version);
        readSurfaceSettings(in, shaderSettings.surface, version);
        readColorSettings(in, shaderSettings.color);
        readFogSettings(in, shaderSettings.fog);
        readBloomSettings(in, shaderSettings.bloom, version);
        if (version >= 19) {
            readEdgeGlowSettings(in, shaderSettings.edgeGlow);
            readLightRaysSettings(in, shaderSettings.lightRays);
            readToneMappingSettings(in, shaderSettings.toneMapping);
        }
        readNoiseReductionSettings(in, shaderSettings.noiseReduction);
        readFractal3DSettings(in, shaderSettings.fractal3D);

        return RFFShaderBinary(std::move(shaderSettings));
    }

    void RFFShaderBinary::readPaletteSettings(std::ifstream &in, ShdPaletteSettings &palette, uint32_t version) {

        uint64_t len;
        IOUtilities::readAndDecode(in, &len);

        palette.colors.resize(len);
        IOUtilities::readAndDecode(in, &palette.colors);
        if (version <= 3) {
            palette.interiorColor = glm::vec4{0, 0, 0, 1};
        } else {
            IOUtilities::readAndDecode(in, &palette.interiorColor);
        }
        IOUtilities::readAndDecode(in, &palette.iterationColoring);
        IOUtilities::readAndDecode(in, &palette.singleIterationColoring);
        IOUtilities::readAndDecode(in, &palette.iterationInterval);
        IOUtilities::readAndDecode(in, &palette.offsetRatio);
        IOUtilities::readAndDecode(in, &palette.animationSpeed);
        if (version >= 12) {
            readAutoIntervalSettings(in, palette.autoInterval);
            IOUtilities::readAndDecode(in, &palette.autoIntervalCycles);
        }
        if (version >= 14) {
            IOUtilities::readAndDecode(in, &palette.equalize);
            IOUtilities::readAndDecode(in, &palette.trimRatio);
        } else {
            palette.equalize = false;
            palette.trimRatio = 0;
        }
        // the older version has only one level
        if (version >= 15)
            readPaletteLevels(in, palette, version);
    }

    void RFFShaderBinary::readPaletteLevels(std::ifstream &in, ShdPaletteSettings &palette, const uint32_t version) {
        // the high levels are always faded since version 17
        if (version <= 16)
            in.ignore(sizeof(bool));
        if (version >= 16)
            IOUtilities::readAndDecode(in, &palette.loopLevels);

        if (version >= 18) {
            IOUtilities::readAndDecode(in, &palette.visibleBegin);
            IOUtilities::readAndDecode(in, &palette.visibleEnd);
            IOUtilities::readAndDecode(in, &palette.hiddenBegin);
            IOUtilities::readAndDecode(in, &palette.hiddenEnd);
        } else {
            // the opacity has no effect in the older version
            palette.visibleBegin = 100;
            palette.visibleEnd = 1000;
            palette.hiddenBegin = 10;
            palette.hiddenEnd = 100;
        }

        uint64_t count = 0;
        IOUtilities::readAndDecode(in, &count);
        std::vector<ShdPaletteLevel> levels(std::min<uint64_t>(count, Constants::Fractal::MAX_PALETTE_LEVELS));
        bool valid = !levels.empty() && count == levels.size();
        for (size_t i = 0; i < levels.size(); ++i) {
            ShdPaletteLevel &level = levels[i];
            IOUtilities::readAndDecode(in, &level.colorOffset);
            IOUtilities::readAndDecode(in, &level.periodMultiplier);
            IOUtilities::readAndDecode(in, &level.powerBase);
            IOUtilities::readAndDecode(in, &level.powerCount);
            IOUtilities::readAndDecode(in, &level.opacity);
            IOUtilities::readAndDecode(in, &level.offsetRatio);
            IOUtilities::readAndDecode(in, &level.animationRatio);
            IOUtilities::readAndDecode(in, &level.source);
            IOUtilities::readAndDecode(in, &level.wave.center);
            IOUtilities::readAndDecode(in, &level.wave.amplitude);
            IOUtilities::readAndDecode(in, &level.wave.frequency);
            IOUtilities::readAndDecode(in, &level.wave.phase);
            IOUtilities::readAndDecode(in, &level.gradient.colorSpace);
            uint64_t keys = 0;
            IOUtilities::readAndDecode(in, &keys);
            valid &= keys <= Constants::Fractal::MAX_GRADIENT_KEYS;
            level.gradient.keys.resize(valid ? keys : 0);
            for (ShdGradientKey &key: level.gradient.keys) {
                IOUtilities::readAndDecode(in, &key.position);
                IOUtilities::readAndDecode(in, &key.color);
                IOUtilities::readAndDecode(in, &key.interpolation);
            }
            // every level must have its own colors
            valid &= level.colorOffset < palette.colors.size() &&
                     (i == 0 ? level.colorOffset == 0 : level.colorOffset > levels[i - 1].colorOffset);
        }
        if (valid)
            palette.levels = std::move(levels);
        else
            vkh::logger::log_err("The levels of the palette are broken");
    }

    void RFFShaderBinary::readStripeSettings(std::ifstream &in, ShdStripeSettings &stripe, uint32_t version) {

        IOUtilities::readAndDecode(in, &stripe.stripeType);
        IOUtilities::readAndDecode(in, &stripe.firstInterval);
        IOUtilities::readAndDecode(in, &stripe.secondInterval);
        IOUtilities::readAndDecode(in, &stripe.opacity);
        IOUtilities::readAndDecode(in, &stripe.offset);
        IOUtilities::readAndDecode(in, &stripe.animationSpeed);
        IOUtilities::readAndDecode(in, &stripe.iterationColoring);
        if (version >= 12) {
            readAutoIntervalSettings(in, stripe.autoInterval);
            IOUtilities::readAndDecode(in, &stripe.firstIntervalCycles);
            IOUtilities::readAndDecode(in, &stripe.secondIntervalCycles);
        }
        if (version >= 19)
            IOUtilities::readAndDecode(in, &stripe.lineWidth);
    }

    void RFFShaderBinary::readSurfaceSettings(std::ifstream &in, ShdSurfaceSettings &surface, uint32_t version) {

        IOUtilities::readAndDecode(in, &surface.depth);
        IOUtilities::readAndDecode(in, &surface.shadowBrightness);
        IOUtilities::readAndDecode(in, &surface.shadowOpacity);
        IOUtilities::readAndDecode(in, &surface.lightZenith);
        IOUtilities::readAndDecode(in, &surface.lightAzimuth);

        if (version <= 1) {
            surface.lightSharpness = 64;
            surface.lightStrength = 0;
            surface.distortionStrength = 0;
            surface.reflectionRatio = 0.04f;
            surface.refractionRatio = 1.5f;
            surface.waveFrequency = 1;
        } else {
            IOUtilities::readAndDecode(in, &surface.lightSharpness);
            IOUtilities::readAndDecode(in, &surface.lightStrength);
            IOUtilities::readAndDecode(in, &surface.distortionStrength);
            IOUtilities::readAndDecode(in, &surface.reflectionRatio);
            IOUtilities::readAndDecode(in, &surface.refractionRatio);
            IOUtilities::readAndDecode(in, &surface.waveFrequency);
        }

        if (version <= 2) {
            surface.waveOffset = {};
        } else {
            IOUtilities::readAndDecode(in, &surface.waveOffset);
        }

        if (version <= 1) {
            surface.waveSpeed = 1;
            surface.waveStrength = 0;
        } else {
            IOUtilities::readAndDecode(in, &surface.waveSpeed);
            IOUtilities::readAndDecode(in, &surface.waveStrength);
        }

        if (version >= 12)
            readAutoIntervalSettings(in, surface.autoInterval);
        if (version >= 19) {
            IOUtilities::readAndDecode(in, &surface.iridescenceStrength);
            IOUtilities::readAndDecode(in, &surface.iridescenceThickness);
            IOUtilities::readAndDecode(in, &surface.iridescenceVariation);
            IOUtilities::readAndDecode(in, &surface.metallicStrength);
            IOUtilities::readAndDecode(in, &surface.metallicRoughness);
        }
    }

    void RFFShaderBinary::readAutoIntervalSettings(std::ifstream &in, ShdAutoIntervalSettings &autoInterval) {

        IOUtilities::readAndDecode(in, &autoInterval.use);
        IOUtilities::readAndDecode(in, &autoInterval.minLogInterval);
        IOUtilities::readAndDecode(in, &autoInterval.maxLogInterval);
    }

    void RFFShaderBinary::readColorSettings(std::ifstream &in, ShdColorSettings &color) {

        IOUtilities::readAndDecode(in, &color.gamma);
        IOUtilities::readAndDecode(in, &color.exposure);
        IOUtilities::readAndDecode(in, &color.hue);
        IOUtilities::readAndDecode(in, &color.saturation);
        IOUtilities::readAndDecode(in, &color.brightness);
        IOUtilities::readAndDecode(in, &color.contrast);
    }

    void RFFShaderBinary::readFogSettings(std::ifstream &in, ShdFogSettings &fog) {

        IOUtilities::readAndDecode(in, &fog.radius);
        IOUtilities::readAndDecode(in, &fog.opacity);
    }

    void RFFShaderBinary::readBloomSettings(std::ifstream &in, ShdBloomSettings &bloom, const uint32_t version) {

        IOUtilities::readAndDecode(in, &bloom.threshold);
        IOUtilities::readAndDecode(in, &bloom.radius);
        IOUtilities::readAndDecode(in, &bloom.softness);
        IOUtilities::readAndDecode(in, &bloom.intensity);
        if (version >= 19)
            IOUtilities::readAndDecode(in, &bloom.saturation);
    }

    void RFFShaderBinary::readEdgeGlowSettings(std::ifstream &in, ShdEdgeGlowSettings &edgeGlow) {

        IOUtilities::readAndDecode(in, &edgeGlow.strength);
        IOUtilities::readAndDecode(in, &edgeGlow.depth);
        IOUtilities::readAndDecode(in, &edgeGlow.sharpness);
        IOUtilities::readAndDecode(in, &edgeGlow.color);
        readAutoIntervalSettings(in, edgeGlow.autoInterval);
    }

    void RFFShaderBinary::readLightRaysSettings(std::ifstream &in, ShdLightRaysSettings &lightRays) {

        IOUtilities::readAndDecode(in, &lightRays.intensity);
        IOUtilities::readAndDecode(in, &lightRays.length);
        IOUtilities::readAndDecode(in, &lightRays.decay);
        IOUtilities::readAndDecode(in, &lightRays.center);
    }

    void RFFShaderBinary::readToneMappingSettings(std::ifstream &in, ShdToneMappingSettings &toneMapping) {

        IOUtilities::readAndDecode(in, &toneMapping.knee);
    }

    void RFFShaderBinary::readNoiseReductionSettings(std::ifstream &in,

                                                     ShdNoiseReductionSettings &noiseReduction) {

        IOUtilities::readAndDecode(in, &noiseReduction.use);
        IOUtilities::readAndDecode(in, &noiseReduction.similarCountThreshold);
        IOUtilities::readAndDecode(in, &noiseReduction.differenceThreshold);
    }

    void RFFShaderBinary::readFractal3DSettings(std::ifstream &in, ShdFractal3DSettings &fractal3d) {

        IOUtilities::readAndDecode(in, &fractal3d.use);
        IOUtilities::readAndDecode(in, &fractal3d.altitude);
        IOUtilities::readAndDecode(in, &fractal3d.rotation);
        IOUtilities::readAndDecode(in, &fractal3d.distance);
        IOUtilities::readAndDecode(in, &fractal3d.baseIteration);
        IOUtilities::readAndDecode(in, &fractal3d.depthDivisor);
    }


    void RFFShaderBinary::write(std::ofstream &out) const {

        const auto &palette = shaderSettings.palette;
        IOUtilities::encodeAndWrite(out, palette.colors.size());
        IOUtilities::encodeAndWrite(out, palette.colors);
        IOUtilities::encodeAndWrite(out, palette.interiorColor);
        IOUtilities::encodeAndWrite(out, palette.iterationColoring);
        IOUtilities::encodeAndWrite(out, palette.singleIterationColoring);
        IOUtilities::encodeAndWrite(out, palette.iterationInterval);
        IOUtilities::encodeAndWrite(out, palette.offsetRatio);
        IOUtilities::encodeAndWrite(out, palette.animationSpeed);
        writeAutoIntervalSettings(out, palette.autoInterval);
        IOUtilities::encodeAndWrite(out, palette.autoIntervalCycles);
        IOUtilities::encodeAndWrite(out, palette.equalize);
        IOUtilities::encodeAndWrite(out, palette.trimRatio);
        writePaletteLevels(out, palette);

        const auto &stripe = shaderSettings.stripe;
        IOUtilities::encodeAndWrite(out, stripe.stripeType);
        IOUtilities::encodeAndWrite(out, stripe.firstInterval);
        IOUtilities::encodeAndWrite(out, stripe.secondInterval);
        IOUtilities::encodeAndWrite(out, stripe.opacity);
        IOUtilities::encodeAndWrite(out, stripe.offset);
        IOUtilities::encodeAndWrite(out, stripe.animationSpeed);
        IOUtilities::encodeAndWrite(out, stripe.iterationColoring);
        writeAutoIntervalSettings(out, stripe.autoInterval);
        IOUtilities::encodeAndWrite(out, stripe.firstIntervalCycles);
        IOUtilities::encodeAndWrite(out, stripe.secondIntervalCycles);
        IOUtilities::encodeAndWrite(out, stripe.lineWidth);

        const auto &surface = shaderSettings.surface;
        IOUtilities::encodeAndWrite(out, surface.depth);
        IOUtilities::encodeAndWrite(out, surface.shadowBrightness);
        IOUtilities::encodeAndWrite(out, surface.shadowOpacity);
        IOUtilities::encodeAndWrite(out, surface.lightZenith);
        IOUtilities::encodeAndWrite(out, surface.lightAzimuth);
        IOUtilities::encodeAndWrite(out, surface.lightSharpness);
        IOUtilities::encodeAndWrite(out, surface.lightStrength);
        IOUtilities::encodeAndWrite(out, surface.distortionStrength);
        IOUtilities::encodeAndWrite(out, surface.reflectionRatio);
        IOUtilities::encodeAndWrite(out, surface.refractionRatio);
        IOUtilities::encodeAndWrite(out, surface.waveFrequency);
        IOUtilities::encodeAndWrite(out, surface.waveOffset);
        IOUtilities::encodeAndWrite(out, surface.waveSpeed);
        IOUtilities::encodeAndWrite(out, surface.waveStrength);
        writeAutoIntervalSettings(out, surface.autoInterval);
        IOUtilities::encodeAndWrite(out, surface.iridescenceStrength);
        IOUtilities::encodeAndWrite(out, surface.iridescenceThickness);
        IOUtilities::encodeAndWrite(out, surface.iridescenceVariation);
        IOUtilities::encodeAndWrite(out, surface.metallicStrength);
        IOUtilities::encodeAndWrite(out, surface.metallicRoughness);

        const auto &color = shaderSettings.color;
        IOUtilities::encodeAndWrite(out, color.gamma);
        IOUtilities::encodeAndWrite(out, color.exposure);
        IOUtilities::encodeAndWrite(out, color.hue);
        IOUtilities::encodeAndWrite(out, color.saturation);
        IOUtilities::encodeAndWrite(out, color.brightness);
        IOUtilities::encodeAndWrite(out, color.contrast);

        const auto &fog = shaderSettings.fog;
        IOUtilities::encodeAndWrite(out, fog.radius);
        IOUtilities::encodeAndWrite(out, fog.opacity);

        const auto &bloom = shaderSettings.bloom;
        IOUtilities::encodeAndWrite(out, bloom.threshold);
        IOUtilities::encodeAndWrite(out, bloom.radius);
        IOUtilities::encodeAndWrite(out, bloom.softness);
        IOUtilities::encodeAndWrite(out, bloom.intensity);
        IOUtilities::encodeAndWrite(out, bloom.saturation);

        const auto &edgeGlow = shaderSettings.edgeGlow;
        IOUtilities::encodeAndWrite(out, edgeGlow.strength);
        IOUtilities::encodeAndWrite(out, edgeGlow.depth);
        IOUtilities::encodeAndWrite(out, edgeGlow.sharpness);
        IOUtilities::encodeAndWrite(out, edgeGlow.color);
        writeAutoIntervalSettings(out, edgeGlow.autoInterval);

        const auto &lightRays = shaderSettings.lightRays;
        IOUtilities::encodeAndWrite(out, lightRays.intensity);
        IOUtilities::encodeAndWrite(out, lightRays.length);
        IOUtilities::encodeAndWrite(out, lightRays.decay);
        IOUtilities::encodeAndWrite(out, lightRays.center);

        const auto &toneMapping = shaderSettings.toneMapping;
        IOUtilities::encodeAndWrite(out, toneMapping.knee);

        const auto &noiseReduction = shaderSettings.noiseReduction;
        IOUtilities::encodeAndWrite(out, noiseReduction.use);
        IOUtilities::encodeAndWrite(out, noiseReduction.similarCountThreshold);
        IOUtilities::encodeAndWrite(out, noiseReduction.differenceThreshold);

        const auto &fractal3d = shaderSettings.fractal3D;
        IOUtilities::encodeAndWrite(out, fractal3d.use);
        IOUtilities::encodeAndWrite(out, fractal3d.altitude);
        IOUtilities::encodeAndWrite(out, fractal3d.rotation);
        IOUtilities::encodeAndWrite(out, fractal3d.distance);
        IOUtilities::encodeAndWrite(out, fractal3d.baseIteration);
        IOUtilities::encodeAndWrite(out, fractal3d.depthDivisor);
    }

    void RFFShaderBinary::writePaletteLevels(std::ofstream &out, const ShdPaletteSettings &palette) {
        IOUtilities::encodeAndWrite(out, palette.loopLevels);

        IOUtilities::encodeAndWrite(out, palette.visibleBegin);
        IOUtilities::encodeAndWrite(out, palette.visibleEnd);
        IOUtilities::encodeAndWrite(out, palette.hiddenBegin);
        IOUtilities::encodeAndWrite(out, palette.hiddenEnd);

        IOUtilities::encodeAndWrite(out, static_cast<uint64_t>(palette.levels.size()));
        for (const ShdPaletteLevel &level: palette.levels) {
            IOUtilities::encodeAndWrite(out, level.colorOffset);
            IOUtilities::encodeAndWrite(out, level.periodMultiplier);
            IOUtilities::encodeAndWrite(out, level.powerBase);
            IOUtilities::encodeAndWrite(out, level.powerCount);
            IOUtilities::encodeAndWrite(out, level.opacity);
            IOUtilities::encodeAndWrite(out, level.offsetRatio);
            IOUtilities::encodeAndWrite(out, level.animationRatio);
            IOUtilities::encodeAndWrite(out, level.source);
            IOUtilities::encodeAndWrite(out, level.wave.center);
            IOUtilities::encodeAndWrite(out, level.wave.amplitude);
            IOUtilities::encodeAndWrite(out, level.wave.frequency);
            IOUtilities::encodeAndWrite(out, level.wave.phase);
            IOUtilities::encodeAndWrite(out, level.gradient.colorSpace);
            IOUtilities::encodeAndWrite(out, static_cast<uint64_t>(level.gradient.keys.size()));
            for (const ShdGradientKey &key: level.gradient.keys) {
                IOUtilities::encodeAndWrite(out, key.position);
                IOUtilities::encodeAndWrite(out, key.color);
                IOUtilities::encodeAndWrite(out, key.interpolation);
            }
        }
    }

    void RFFShaderBinary::writeAutoIntervalSettings(std::ofstream &out, const ShdAutoIntervalSettings &autoInterval) {

        IOUtilities::encodeAndWrite(out, autoInterval.use);
        IOUtilities::encodeAndWrite(out, autoInterval.minLogInterval);
        IOUtilities::encodeAndWrite(out, autoInterval.maxLogInterval);
    }

} // namespace merutilm::rff2
