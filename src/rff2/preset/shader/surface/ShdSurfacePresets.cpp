//
// Created by Merutilm on 2025-05-28.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#include "ShdSurfacePresets.hpp"

namespace merutilm::rff2 {
    namespace {
        ShdSurfaceSettings createSurface(const float depth, const float shadowBrightness, const float shadowOpacity,
                                         const float lightZenith = 0) {
            return {.depth = depth,
                    .shadowBrightness = shadowBrightness,
                    .shadowOpacity = shadowOpacity,
                    .lightZenith = lightZenith,
                    .lightAzimuth = 135,
                    .lightSharpness = 64,
                    .lightStrength = 1,
                    .distortionStrength = 0,
                    .reflectionRatio = 0.04f,
                    .refractionRatio = 1.5f,
                    .waveFrequency = 1,
                    .waveSpeed = 1,
                    .waveStrength = 0};
        }

        ShdSurfaceSettings createGlossy() {
            ShdSurfaceSettings result = createSurface(300, 0.35f, 0.8f, 35);
            result.lightSharpness = 24;
            result.lightStrength = 0.6f;
            return result;
        }

        ShdSurfaceSettings createSoftClay() {
            ShdSurfaceSettings result = createSurface(80, 0.45f, 0.8f, 40);
            result.lightStrength = 0;
            return result;
        }

        ShdSurfaceSettings createDeepRelief() {
            ShdSurfaceSettings result = createSurface(1500, 0.1f, 0.9f, 25);
            result.lightSharpness = 16;
            result.lightStrength = 0.3f;
            return result;
        }

        ShdSurfaceSettings createWater() {
            ShdSurfaceSettings result = createSurface(120, 0.5f, 0.6f, 45);
            result.lightSharpness = 48;
            result.lightStrength = 0.5f;
            result.distortionStrength = 0.06f;
            result.refractionRatio = 1.33f;
            result.waveFrequency = 1.5f;
            result.waveSpeed = 0.6f;
            result.waveStrength = 0.35f;
            return result;
        }

        ShdSurfaceSettings createGlass() {
            ShdSurfaceSettings result = createSurface(300, 0.6f, 0.4f, 45);
            result.lightSharpness = 96;
            result.lightStrength = 0.8f;
            result.distortionStrength = 0.12f;
            result.reflectionRatio = 0.1f;
            return result;
        }

        ShdSurfaceSettings createSoapBubble() {
            ShdSurfaceSettings result = createSurface(300, 0.6f, 0.5f, 45);
            result.lightSharpness = 48;
            result.lightStrength = 0.4f;
            result.iridescenceStrength = 0.7f;
            result.iridescenceThickness = 420;
            result.iridescenceVariation = 0.8f;
            return result;
        }

        ShdSurfaceSettings createMotherOfPearl() {
            ShdSurfaceSettings result = createSurface(150, 0.6f, 0.5f, 45);
            result.lightSharpness = 12;
            result.lightStrength = 0.25f;
            result.iridescenceStrength = 0.45f;
            result.iridescenceThickness = 300;
            result.iridescenceVariation = 0.3f;
            return result;
        }

        ShdSurfaceSettings createChrome() {
            ShdSurfaceSettings result = createSurface(300, 0.5f, 0.4f, 35);
            result.lightSharpness = 48;
            result.lightStrength = 0.4f;
            result.metallicStrength = 1;
            result.metallicRoughness = 0.1f;
            return result;
        }

        ShdSurfaceSettings createBrushedMetal() {
            ShdSurfaceSettings result = createSurface(200, 0.4f, 0.6f, 35);
            result.lightSharpness = 8;
            result.lightStrength = 0.15f;
            result.metallicStrength = 0.8f;
            result.metallicRoughness = 0.7f;
            return result;
        }

        ShdSurfaceSettings createCeramic() {
            ShdSurfaceSettings result = createSurface(60, 0.5f, 0.6f, 50);
            result.lightSharpness = 128;
            result.lightStrength = 0.9f;
            result.reflectionRatio = 0.08f;
            return result;
        }
    } // namespace

    ShdSurfacePresets::ShdSurfacePresets(const Type type) : type(type) {}

    std::string ShdSurfacePresets::getName() const { return NAMES[static_cast<size_t>(type)]; }

    ShdSurfaceSettings ShdSurfacePresets::genSurface() const {
        switch (type) {
            using enum Type;
            case HIGH_CONTRAST:
                return createSurface(300, 0, 1);
            case REFLECTIVE:
                return createSurface(300, 0.5f, 1);
            case TRANSLUCENT:
                return createSurface(300, 0, 0.5f);
            case REVERSED:
                return createSurface(-300, 0, 0.5f);
            case MICRO:
                return createSurface(3, 0, 0.5f);
            case NANO:
                return createSurface(0.003f, 0, 0.5f);
            case GLOSSY:
                return createGlossy();
            case SOFT_CLAY:
                return createSoftClay();
            case DEEP_RELIEF:
                return createDeepRelief();
            case WATER:
                return createWater();
            case GLASS:
                return createGlass();
            case SOAP_BUBBLE:
                return createSoapBubble();
            case MOTHER_OF_PEARL:
                return createMotherOfPearl();
            case CHROME:
                return createChrome();
            case BRUSHED_METAL:
                return createBrushedMetal();
            case CERAMIC:
                return createCeramic();
            default:
                return createSurface(0, 0, 1, 30);
        }
    }
} // namespace merutilm::rff2
