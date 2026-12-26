//
// Created by Merutilm on 2025-07-19.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <memory>
#include "../../algorithm/IterationDistribution.hpp"
#include "../../algorithm/ModularIteration.hpp"
#include "vulkan-helper/engine/manage/DescriptorManager.hpp"
#include "vulkan-helper/engine/wrapped/DescriptorTemplate.hpp"

namespace merutilm::rff2::SharedDescriptorTemplate {
    struct DescCamera3D final : public vkh::DescriptorTemplate {
        static constexpr uint32_t ID = 0;
        static constexpr VkShaderStageFlags STAGE = VK_SHADER_STAGE_VERTEX_BIT;

        static constexpr uint32_t BINDING_UBO_CAMERA = 0;

        static constexpr uint32_t TARGET_CAMERA_MODEL = 0;
        static constexpr uint32_t TARGET_CAMERA_VIEW = 1;
        static constexpr uint32_t TARGET_CAMERA_PROJ = 2;

        void configure(vkh::Core &core, vkh::SharedResource &sharedResource,
                       std::vector<vkh::DescriptorManager> &managers) override {
            auto bufferManager = vkh::HostDataObjectManager();

            bufferManager.reserve<glm::mat4>(TARGET_CAMERA_MODEL);
            bufferManager.reserve<glm::mat4>(TARGET_CAMERA_VIEW);
            bufferManager.reserve<glm::mat4>(TARGET_CAMERA_PROJ);

            auto ubo = std::make_unique<vkh::Uniform>(core, std::move(bufferManager),
                                                      vkh::BufferLocalization::ALWAYS_EXPOSED, true);
            auto descManager = vkh::DescriptorManager();
            descManager.appendUBO(BINDING_UBO_CAMERA, STAGE, std::move(ubo));
            managers.emplace_back(std::move(descManager));
        }
    };

    struct DescTime final : public vkh::DescriptorTemplate {
        static constexpr uint32_t ID = 1;
        static constexpr VkShaderStageFlags STAGE =
                VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT;

        static constexpr uint32_t BINDING_UBO_TIME = 0;

        static constexpr uint32_t TARGET_TIME_CURRENT = 0;

        void configure(vkh::Core &core, vkh::SharedResource &sharedResource,
                       std::vector<vkh::DescriptorManager> &managers) override {
            auto bufferManager = vkh::HostDataObjectManager();
            bufferManager.reserve<double>(TARGET_TIME_CURRENT);
            auto ubo = std::make_unique<vkh::Uniform>(core, std::move(bufferManager),
                                                      vkh::BufferLocalization::ALWAYS_EXPOSED, true);
            auto descManager = vkh::DescriptorManager();
            descManager.appendUBO(BINDING_UBO_TIME, STAGE, std::move(ubo));
            managers.emplace_back(std::move(descManager));
        }
    };

    struct DescIteration final : public vkh::DescriptorTemplate {
        static constexpr uint32_t ID = 2;
        static constexpr VkShaderStageFlags STAGE =
                VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT;

        static constexpr uint32_t BINDING_UBO_ITERATION_INFO = 0;
        static constexpr uint32_t BINDING_SSBO_ITERATION_MATRIX = 1;
        static constexpr uint32_t BINDING_SSBO_MODULAR_ITERATION = 2;

        static constexpr uint32_t TARGET_UBO_ITERATION_EXTENT = 0;
        static constexpr uint32_t TARGET_UBO_ITERATION_LOG_MAX = 1;
        static constexpr uint32_t TARGET_UBO_ITERATION_MODULAR_LENGTHS = 2; // ~ 2 + MODULAR_CHANNELS

        // each channel of the video has all elements below. It is the array of the structure in the shader.
        static constexpr uint32_t TARGET_UBO_ITERATION_AUTO_INTERVALS =
                TARGET_UBO_ITERATION_MODULAR_LENGTHS + MODULAR_CHANNELS; // + channel * AUTO_ELEMENTS + AUTO_*
        static constexpr uint32_t AUTO_LENGTH = 0;
        static constexpr uint32_t AUTO_LOG_START = 1;
        static constexpr uint32_t AUTO_MODULAR_START = 2;
        static constexpr uint32_t AUTO_PHASE = 3;
        static constexpr uint32_t AUTO_ELEMENTS = 4;

        static constexpr uint32_t TARGET_UBO_ITERATION_RANK_POINTS =
                TARGET_UBO_ITERATION_AUTO_INTERVALS + VIDEO_MODULAR_CHANNELS * AUTO_ELEMENTS;
        static constexpr uint32_t TARGET_UBO_ITERATION_RANK_MODULAR = TARGET_UBO_ITERATION_RANK_POINTS + 1;
        static constexpr uint32_t TARGET_UBO_ITERATION_RANK_CYCLES = TARGET_UBO_ITERATION_RANK_MODULAR + 1;
        static constexpr uint32_t TARGET_UBO_ITERATION_NEXT_PALETTE_RATIO = TARGET_UBO_ITERATION_RANK_CYCLES + 1;
        static constexpr uint32_t TARGET_UBO_ITERATION_NEXT_RANK_POINTS = TARGET_UBO_ITERATION_NEXT_PALETTE_RATIO + 1;
        static constexpr uint32_t TARGET_UBO_ITERATION_RANKS = TARGET_UBO_ITERATION_NEXT_RANK_POINTS + 1;
        static constexpr uint32_t TARGET_UBO_ITERATION_NEXT_RANKS = TARGET_UBO_ITERATION_RANKS + 1;
        static constexpr uint32_t TARGET_UBO_ITERATION_STRENGTHS = TARGET_UBO_ITERATION_NEXT_RANKS + 1;
        static constexpr uint32_t TARGET_UBO_ITERATION_NEXT_STRENGTHS = TARGET_UBO_ITERATION_STRENGTHS + 1;
        static constexpr uint32_t TARGET_UBO_ITERATION_LOG_UNIT = TARGET_UBO_ITERATION_NEXT_STRENGTHS + 1;
        static constexpr uint32_t TARGET_UBO_ITERATION_SKIPPED_LOOPS = TARGET_UBO_ITERATION_LOG_UNIT + 1;
        static constexpr uint32_t TARGET_UBO_ITERATION_EDGE_GLOW_LENGTH = TARGET_UBO_ITERATION_SKIPPED_LOOPS + 1;

        static constexpr uint32_t TARGET_SSBO_LOG_ITERATION_BUFFER = 0;

        void configure(vkh::Core &core, vkh::SharedResource &sharedResource,
                       std::vector<vkh::DescriptorManager> &managers) override {
            auto descManager = vkh::DescriptorManager();

            auto infoManager = vkh::HostDataObjectManager();
            infoManager.reserve<glm::uvec2>(TARGET_UBO_ITERATION_EXTENT);
            infoManager.reserve<double>(TARGET_UBO_ITERATION_LOG_MAX);
            for (uint32_t i = 0; i < MODULAR_CHANNELS; ++i) {
                infoManager.reserve<double>(TARGET_UBO_ITERATION_MODULAR_LENGTHS + i);
            }
            // 48 bytes are already used, so the array of the structure is aligned
            for (uint32_t i = 0; i < VIDEO_MODULAR_CHANNELS * AUTO_ELEMENTS; ++i) {
                infoManager.reserve<double>(TARGET_UBO_ITERATION_AUTO_INTERVALS + i);
            }
            infoManager.reserve<uint32_t>(TARGET_UBO_ITERATION_RANK_POINTS);
            infoManager.reserve<uint32_t>(TARGET_UBO_ITERATION_RANK_MODULAR);
            infoManager.reserve<double>(TARGET_UBO_ITERATION_RANK_CYCLES);
            infoManager.reserve<double>(TARGET_UBO_ITERATION_NEXT_PALETTE_RATIO);
            infoManager.reserve<uint32_t>(TARGET_UBO_ITERATION_NEXT_RANK_POINTS);
            // x : iteration, y : rank. Two tables are consecutive, so they are a single array in the shader.
            for (const uint32_t target: {TARGET_UBO_ITERATION_RANKS, TARGET_UBO_ITERATION_NEXT_RANKS}) {
                infoManager.reserveArray<glm::dvec2>(target, IterationDistribution::MAX_TABLE_SIZE, 16);
            }
            // the strengths of the palette layers, 4 layers for each vector
            for (const uint32_t target: {TARGET_UBO_ITERATION_STRENGTHS, TARGET_UBO_ITERATION_NEXT_STRENGTHS}) {
                infoManager.reserveArray<glm::vec4>(target, Constants::Fractal::MAX_PALETTE_LAYERS / 4, 16);
            }
            infoManager.reserve<double>(TARGET_UBO_ITERATION_LOG_UNIT);
            infoManager.reserve<double>(TARGET_UBO_ITERATION_SKIPPED_LOOPS);
            infoManager.reserve<double>(TARGET_UBO_ITERATION_EDGE_GLOW_LENGTH);

            auto bufferManager = vkh::HostDataObjectManager();
            bufferManager.reserveArray<double>(TARGET_SSBO_LOG_ITERATION_BUFFER, 1);

            auto ubo = std::make_unique<vkh::Uniform>(core, std::move(infoManager),
                                                      vkh::BufferLocalization::BIDIRECTIONAL, false);
            auto ssbo = std::make_unique<vkh::ShaderStorage>(core, std::move(bufferManager),
                                                             vkh::BufferLocalization::BIDIRECTIONAL, false);

            // all channels are placed consecutively, [channel * width * height + index]
            // dummyBuffer is bound while the modular iteration is not used
            auto modularSSBO = std::make_unique<vkh::ExternShaderStorage>(sharedResource.dummyBuffer);
            descManager.appendUBO(BINDING_UBO_ITERATION_INFO, STAGE, std::move(ubo));
            descManager.appendSSBO(BINDING_SSBO_ITERATION_MATRIX, STAGE, std::move(ssbo));
            descManager.appendExternSSBO(BINDING_SSBO_MODULAR_ITERATION, STAGE, std::move(modularSSBO));

            managers.emplace_back(std::move(descManager));
        }
    };


    struct DescPalette final : public vkh::DescriptorTemplate {
        static constexpr uint32_t ID = 3;
        static constexpr VkShaderStageFlags STAGE =
                VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT;

        static constexpr uint32_t BINDING_SSBO_PALETTE = 0;

        static constexpr uint32_t TARGET_PALETTE_LAYER_COUNT = 0;
        static constexpr uint32_t TARGET_PALETTE_INTERVAL = 1;
        static constexpr uint32_t TARGET_PALETTE_SMOOTHING = 2;
        static constexpr uint32_t TARGET_PALETTE_SINGLE_SMOOTHING = 3;
        static constexpr uint32_t TARGET_PALETTE_ANIMATION_SPEED = 4;
        static constexpr uint32_t TARGET_PALETTE_FADED_BY_PIXEL = 5;
        static constexpr uint32_t TARGET_PALETTE_PICKED_BY_PIXEL = 6;
        static constexpr uint32_t TARGET_PALETTE_LOOPED = 7;
        static constexpr uint32_t TARGET_PALETTE_LOG_VISIBLE_BEGIN = 8;
        static constexpr uint32_t TARGET_PALETTE_LOG_VISIBLE_END = 9;
        static constexpr uint32_t TARGET_PALETTE_LOG_HIDDEN_BEGIN = 10;
        static constexpr uint32_t TARGET_PALETTE_LOG_HIDDEN_END = 11;
        static constexpr uint32_t TARGET_PALETTE_LAYERS = 12;
        static constexpr uint32_t TARGET_PALETTE_INTERIOR = 13;
        static constexpr uint32_t TARGET_PALETTE_COLORS = 14;

        void configure(vkh::Core &core, vkh::SharedResource &sharedResource,
                       std::vector<vkh::DescriptorManager> &managers) override {
            auto bufferManager = vkh::HostDataObjectManager();
            bufferManager.reserve<uint32_t>(TARGET_PALETTE_LAYER_COUNT);
            bufferManager.reserve<float>(TARGET_PALETTE_INTERVAL);
            bufferManager.reserve<uint32_t>(TARGET_PALETTE_SMOOTHING);
            bufferManager.reserve<uint32_t>(TARGET_PALETTE_SINGLE_SMOOTHING);
            bufferManager.reserve<float>(TARGET_PALETTE_ANIMATION_SPEED);
            bufferManager.reserve<uint32_t>(TARGET_PALETTE_FADED_BY_PIXEL);
            bufferManager.reserve<uint32_t>(TARGET_PALETTE_PICKED_BY_PIXEL);
            bufferManager.reserve<uint32_t>(TARGET_PALETTE_LOOPED);
            bufferManager.reserve<float>(TARGET_PALETTE_LOG_VISIBLE_BEGIN);
            bufferManager.reserve<float>(TARGET_PALETTE_LOG_VISIBLE_END);
            bufferManager.reserve<float>(TARGET_PALETTE_LOG_HIDDEN_BEGIN);
            bufferManager.reserve<float>(TARGET_PALETTE_LOG_HIDDEN_END);
            bufferManager.reserveArray<ShdPaletteLayer>(TARGET_PALETTE_LAYERS, Constants::Fractal::MAX_PALETTE_LAYERS);
            bufferManager.reserve<glm::vec4>(TARGET_PALETTE_INTERIOR, 16);
            bufferManager.reserveArray<glm::vec4>(TARGET_PALETTE_COLORS, 0, 16);

            auto ssbo = std::make_unique<vkh::ShaderStorage>(core, std::move(bufferManager),
                                                             vkh::BufferLocalization::BIDIRECTIONAL, false);
            auto descManager = vkh::DescriptorManager();

            descManager.appendSSBO(BINDING_SSBO_PALETTE, STAGE, std::move(ssbo));
            managers.emplace_back(std::move(descManager));
        }
    };

    struct DescStripe final : public vkh::DescriptorTemplate {
        static constexpr uint32_t ID = 4;
        static constexpr VkShaderStageFlags STAGE = VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

        static constexpr uint32_t BINDING_UBO_STRIPE = 0;

        static constexpr uint32_t TARGET_STRIPE_TYPE = 0;
        static constexpr uint32_t TARGET_STRIPE_FIRST_INTERVAL = 1;
        static constexpr uint32_t TARGET_STRIPE_SECOND_INTERVAL = 2;
        static constexpr uint32_t TARGET_STRIPE_OPACITY = 3;
        static constexpr uint32_t TARGET_STRIPE_OFFSET = 4;
        static constexpr uint32_t TARGET_STRIPE_ANIMATION_SPEED = 5;
        static constexpr uint32_t TARGET_STRIPE_ITERATION_COLORING = 6;
        static constexpr uint32_t TARGET_STRIPE_LINE_WIDTH = 7;


        void configure(vkh::Core &core, vkh::SharedResource &sharedResource,
                       std::vector<vkh::DescriptorManager> &managers) override {
            auto bufferManager = vkh::HostDataObjectManager();
            bufferManager.reserve<uint32_t>(TARGET_STRIPE_TYPE);
            bufferManager.reserve<float>(TARGET_STRIPE_FIRST_INTERVAL);
            bufferManager.reserve<float>(TARGET_STRIPE_SECOND_INTERVAL);
            bufferManager.reserve<float>(TARGET_STRIPE_OPACITY);
            bufferManager.reserve<float>(TARGET_STRIPE_OFFSET);
            bufferManager.reserve<float>(TARGET_STRIPE_ANIMATION_SPEED);
            bufferManager.reserve<uint32_t>(TARGET_STRIPE_ITERATION_COLORING);
            bufferManager.reserve<float>(TARGET_STRIPE_LINE_WIDTH);
            auto ubo = std::make_unique<vkh::Uniform>(core, std::move(bufferManager),
                                                      vkh::BufferLocalization::BIDIRECTIONAL, false);
            auto descManager = vkh::DescriptorManager();
            descManager.appendUBO(BINDING_UBO_STRIPE, STAGE, std::move(ubo));
            managers.emplace_back(std::move(descManager));
        }
    };

    struct DescFractalSurface final : public vkh::DescriptorTemplate {
        static constexpr uint32_t ID = 5;
        static constexpr VkShaderStageFlags STAGE =
                VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT;

        static constexpr uint32_t BINDING_UBO_SURFACE = 0;

        static constexpr uint32_t TARGET_SURFACE_DEPTH = 0;
        static constexpr uint32_t TARGET_SURFACE_SHADOW_BRIGHTNESS = 1;
        static constexpr uint32_t TARGET_SURFACE_SHADOW_OPACITY = 2;
        static constexpr uint32_t TARGET_SURFACE_LIGHT_ZENITH = 3;
        static constexpr uint32_t TARGET_SURFACE_LIGHT_AZIMUTH = 4;
        static constexpr uint32_t TARGET_SURFACE_LIGHT_SHARPNESS = 5;
        static constexpr uint32_t TARGET_SURFACE_LIGHT_STRENGTH = 6;
        static constexpr uint32_t TARGET_SURFACE_DISTORTION_STRENGTH = 7;
        static constexpr uint32_t TARGET_SURFACE_REFLECTION_RATIO = 8;
        static constexpr uint32_t TARGET_SURFACE_REFRACTION_RATIO = 9;
        static constexpr uint32_t TARGET_SURFACE_WAVE_FREQUENCY = 10;
        static constexpr uint32_t TARGET_SURFACE_WAVE_OFFSET = 11;
        static constexpr uint32_t TARGET_SURFACE_WAVE_SPEED = 12;
        static constexpr uint32_t TARGET_SURFACE_WAVE_STRENGTH = 13;
        static constexpr uint32_t TARGET_SURFACE_IRIDESCENCE_STRENGTH = 14;
        static constexpr uint32_t TARGET_SURFACE_IRIDESCENCE_THICKNESS = 15;
        static constexpr uint32_t TARGET_SURFACE_IRIDESCENCE_VARIATION = 16;
        static constexpr uint32_t TARGET_SURFACE_METALLIC_STRENGTH = 17;
        static constexpr uint32_t TARGET_SURFACE_METALLIC_ROUGHNESS = 18;


        void configure(vkh::Core &core, vkh::SharedResource &sharedResource,
                       std::vector<vkh::DescriptorManager> &managers) override {
            auto bufferManager = vkh::HostDataObjectManager();
            bufferManager.reserve<float>(TARGET_SURFACE_DEPTH);
            bufferManager.reserve<float>(TARGET_SURFACE_SHADOW_BRIGHTNESS);
            bufferManager.reserve<float>(TARGET_SURFACE_SHADOW_OPACITY);
            bufferManager.reserve<float>(TARGET_SURFACE_LIGHT_ZENITH);
            bufferManager.reserve<float>(TARGET_SURFACE_LIGHT_AZIMUTH);
            bufferManager.reserve<float>(TARGET_SURFACE_LIGHT_SHARPNESS);
            bufferManager.reserve<float>(TARGET_SURFACE_LIGHT_STRENGTH);
            bufferManager.reserve<float>(TARGET_SURFACE_DISTORTION_STRENGTH);
            bufferManager.reserve<float>(TARGET_SURFACE_REFLECTION_RATIO);
            bufferManager.reserve<float>(TARGET_SURFACE_REFRACTION_RATIO);
            bufferManager.reserve<float>(TARGET_SURFACE_WAVE_FREQUENCY);
            bufferManager.reserve<glm::vec2>(TARGET_SURFACE_WAVE_OFFSET, 8);
            bufferManager.reserve<float>(TARGET_SURFACE_WAVE_SPEED);
            bufferManager.reserve<float>(TARGET_SURFACE_WAVE_STRENGTH);
            bufferManager.reserve<float>(TARGET_SURFACE_IRIDESCENCE_STRENGTH);
            bufferManager.reserve<float>(TARGET_SURFACE_IRIDESCENCE_THICKNESS);
            bufferManager.reserve<float>(TARGET_SURFACE_IRIDESCENCE_VARIATION);
            bufferManager.reserve<float>(TARGET_SURFACE_METALLIC_STRENGTH);
            bufferManager.reserve<float>(TARGET_SURFACE_METALLIC_ROUGHNESS);
            auto ubo = std::make_unique<vkh::Uniform>(core, std::move(bufferManager),
                                                      vkh::BufferLocalization::BIDIRECTIONAL, true);
            auto descManager = vkh::DescriptorManager();
            descManager.appendUBO(BINDING_UBO_SURFACE, STAGE, std::move(ubo));
            managers.emplace_back(std::move(descManager));
        }
    };

    struct DescColor final : public vkh::DescriptorTemplate {
        static constexpr uint32_t ID = 6;
        static constexpr VkShaderStageFlags STAGE = VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT;

        static constexpr uint32_t BINDING_UBO_COLOR = 0;

        static constexpr uint32_t TARGET_COLOR_GAMMA = 0;
        static constexpr uint32_t TARGET_COLOR_EXPOSURE = 1;
        static constexpr uint32_t TARGET_COLOR_HUE = 2;
        static constexpr uint32_t TARGET_COLOR_SATURATION = 3;
        static constexpr uint32_t TARGET_COLOR_BRIGHTNESS = 4;
        static constexpr uint32_t TARGET_COLOR_CONTRAST = 5;


        void configure(vkh::Core &core, vkh::SharedResource &sharedResource,
                       std::vector<vkh::DescriptorManager> &managers) override {
            auto bufferManager = vkh::HostDataObjectManager();
            bufferManager.reserve<float>(TARGET_COLOR_GAMMA);
            bufferManager.reserve<float>(TARGET_COLOR_EXPOSURE);
            bufferManager.reserve<float>(TARGET_COLOR_HUE);
            bufferManager.reserve<float>(TARGET_COLOR_SATURATION);
            bufferManager.reserve<float>(TARGET_COLOR_BRIGHTNESS);
            bufferManager.reserve<float>(TARGET_COLOR_CONTRAST);
            auto ubo = std::make_unique<vkh::Uniform>(core, std::move(bufferManager),
                                                      vkh::BufferLocalization::BIDIRECTIONAL, false);
            auto descManager = vkh::DescriptorManager();
            descManager.appendUBO(BINDING_UBO_COLOR, STAGE, std::move(ubo));
            managers.emplace_back(std::move(descManager));
        }
    };

    struct DescFog final : public vkh::DescriptorTemplate {
        static constexpr uint32_t ID = 7;
        static constexpr VkShaderStageFlags STAGE = VK_SHADER_STAGE_FRAGMENT_BIT;

        static constexpr uint32_t BINDING_UBO_FOG = 0;

        static constexpr uint32_t TARGET_FOG_RADIUS = 0;
        static constexpr uint32_t TARGET_FOG_OPACITY = 1;

        void configure(vkh::Core &core, vkh::SharedResource &sharedResource,
                       std::vector<vkh::DescriptorManager> &managers) override {
            auto descManager = vkh::DescriptorManager();

            auto bufferManager = vkh::HostDataObjectManager();
            bufferManager.reserve<float>(TARGET_FOG_RADIUS);
            bufferManager.reserve<float>(TARGET_FOG_OPACITY);
            auto ubo = std::make_unique<vkh::Uniform>(core, std::move(bufferManager),
                                                      vkh::BufferLocalization::BIDIRECTIONAL, false);
            descManager.appendUBO(BINDING_UBO_FOG, STAGE, std::move(ubo));
            managers.emplace_back(std::move(descManager));
        }
    };

    struct DescBloom final : public vkh::DescriptorTemplate {
        static constexpr uint32_t ID = 8;
        static constexpr VkShaderStageFlags STAGE = VK_SHADER_STAGE_FRAGMENT_BIT;

        static constexpr uint32_t BINDING_UBO_BLOOM = 0;

        static constexpr uint32_t TARGET_BLOOM_THRESHOLD = 0;
        static constexpr uint32_t TARGET_BLOOM_RADIUS = 1;
        static constexpr uint32_t TARGET_BLOOM_SOFTNESS = 2;
        static constexpr uint32_t TARGET_BLOOM_INTENSITY = 3;
        static constexpr uint32_t TARGET_BLOOM_SATURATION = 4;


        void configure(vkh::Core &core, vkh::SharedResource &sharedResource,
                       std::vector<vkh::DescriptorManager> &managers) override {
            auto bufferManager = vkh::HostDataObjectManager();
            bufferManager.reserve<float>(TARGET_BLOOM_THRESHOLD);
            bufferManager.reserve<float>(TARGET_BLOOM_RADIUS);
            bufferManager.reserve<float>(TARGET_BLOOM_SOFTNESS);
            bufferManager.reserve<float>(TARGET_BLOOM_INTENSITY);
            bufferManager.reserve<float>(TARGET_BLOOM_SATURATION);
            auto ubo = std::make_unique<vkh::Uniform>(core, std::move(bufferManager),
                                                      vkh::BufferLocalization::BIDIRECTIONAL, false);
            auto descManager = vkh::DescriptorManager();
            descManager.appendUBO(BINDING_UBO_BLOOM, STAGE, std::move(ubo));
            managers.emplace_back(std::move(descManager));
        }
    };

    struct DescNoiseReduction final : public vkh::DescriptorTemplate {
        static constexpr uint32_t ID = 9;
        static constexpr VkShaderStageFlags STAGE = VK_SHADER_STAGE_FRAGMENT_BIT;

        static constexpr uint32_t BINDING_UBO_NOISE_REDUCTION = 0;

        static constexpr uint32_t TARGET_NOISE_REDUCTION_USE = 0;
        static constexpr uint32_t TARGET_NOISE_REDUCTION_SIMILAR_COUNT_THRESHOLD = 1;
        static constexpr uint32_t TARGET_NOISE_REDUCTION_DIFFERENCE_THRESHOLD = 2;


        void configure(vkh::Core &core, vkh::SharedResource &sharedResource,
                       std::vector<vkh::DescriptorManager> &managers) override {
            auto bufferManager = vkh::HostDataObjectManager();
            bufferManager.reserve<bool>(TARGET_NOISE_REDUCTION_USE);
            bufferManager.reserve<uint32_t>(TARGET_NOISE_REDUCTION_SIMILAR_COUNT_THRESHOLD);
            bufferManager.reserve<float>(TARGET_NOISE_REDUCTION_DIFFERENCE_THRESHOLD);
            auto ubo = std::make_unique<vkh::Uniform>(core, std::move(bufferManager),
                                                      vkh::BufferLocalization::BIDIRECTIONAL, false);
            auto descManager = vkh::DescriptorManager();
            descManager.appendUBO(BINDING_UBO_NOISE_REDUCTION, STAGE, std::move(ubo));
            managers.emplace_back(std::move(descManager));
        }
    };

    struct DescVideo final : public vkh::DescriptorTemplate {
        static constexpr uint32_t ID = 10;
        static constexpr VkShaderStageFlags STAGE = VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT;

        static constexpr uint32_t BINDING_UBO_VIDEO = 0;

        static constexpr uint32_t TARGET_VIDEO_DEFAULT_ZOOM_INCREMENT = 0;
        static constexpr uint32_t TARGET_VIDEO_CURRENT_FRAME = 1;


        void configure(vkh::Core &core, vkh::SharedResource &sharedResource,
                       std::vector<vkh::DescriptorManager> &managers) override {
            auto bufferManager = vkh::HostDataObjectManager();
            bufferManager.reserve<double>(TARGET_VIDEO_DEFAULT_ZOOM_INCREMENT);
            bufferManager.reserve<double>(TARGET_VIDEO_CURRENT_FRAME);
            auto ubo = std::make_unique<vkh::Uniform>(core, std::move(bufferManager),
                                                      vkh::BufferLocalization::BIDIRECTIONAL, true);
            auto descManager = vkh::DescriptorManager();
            descManager.appendUBO(BINDING_UBO_VIDEO, STAGE, std::move(ubo));
            managers.emplace_back(std::move(descManager));
        }
    };
#ifdef USE_EXPERIMENTAL_3D

    struct DescFractal3D final : public vkh::DescriptorTemplate {
        static constexpr uint32_t ID = 11;
        static constexpr VkShaderStageFlags STAGE = VK_SHADER_STAGE_VERTEX_BIT;

        static constexpr uint32_t BINDING_UBO_F3D = 0;

        static constexpr uint32_t TARGET_F3D_BASE_ITERATION = 0;
        static constexpr uint32_t TARGET_F3D_DEPTH_DIVISOR = 1;
        static constexpr uint32_t TARGET_F3D_ROTATION = 2;


        void configure(vkh::Core &core, vkh::SharedResource &sharedResource,
                       std::vector<vkh::DescriptorManager> &managers) override {
            auto bufferManager = vkh::HostDataObjectManager();
            bufferManager.reserve<float>(TARGET_F3D_BASE_ITERATION);
            bufferManager.reserve<float>(TARGET_F3D_DEPTH_DIVISOR);
            bufferManager.reserve<float>(TARGET_F3D_ROTATION);
            auto ubo = std::make_unique<vkh::Uniform>(core, std::move(bufferManager),
                                                      vkh::BufferLocalization::BIDIRECTIONAL, false);
            auto descManager = vkh::DescriptorManager();
            descManager.appendUBO(BINDING_UBO_F3D, STAGE, std::move(ubo));
            managers.emplace_back(std::move(descManager));
        }
    };

#endif
    struct DescRenderMetaIterationVariant : public vkh::DescriptorTemplate {

        static constexpr uint32_t ID = 12;

        void configure(vkh::Core &core, vkh::SharedResource &sharedResource,
                       std::vector<vkh::DescriptorManager> &managers) override {
            DescIteration().configure(core, sharedResource, managers);
        };
    };


    struct DescBatchResult : public vkh::DescriptorTemplate {
        static constexpr uint32_t ID = 13;
        static constexpr VkShaderStageFlags STAGE = VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

        static constexpr uint32_t BINDING_BATCH_RESULT_SSBO = 0;
        static constexpr uint32_t TARGET_BATCH_RESULT_COMPLETED = 0;
        void configure(vkh::Core &core, vkh::SharedResource &sharedResource, std::vector<vkh::DescriptorManager> &managers) override {

            vkh::HostDataObjectManager homRmBatchResult;
            homRmBatchResult.reserveArray<uint32_t>(TARGET_BATCH_RESULT_COMPLETED, 1);
            auto rmBatchResultSSBO = std::make_unique<vkh::ShaderStorage>(
                    core, std::move(homRmBatchResult), vkh::BufferLocalization::BIDIRECTIONAL, false);


            vkh::DescriptorManager descManager;
            descManager.appendSSBO(BINDING_BATCH_RESULT_SSBO, STAGE,
                                   std::move(rmBatchResultSSBO));
            managers.emplace_back(std::move(descManager));
        }
    };

    struct DescSmoothZoom : public vkh::DescriptorTemplate {
        static constexpr uint32_t ID = 14;
        static constexpr VkShaderStageFlags STAGE = VK_SHADER_STAGE_FRAGMENT_BIT;
        static constexpr uint32_t BINDING_SMOOTH_ZOOM_UBO = 0;
        static constexpr uint32_t TARGET_SMOOTH_ZOOM_POSITION_DELTA = 0;
        static constexpr uint32_t TARGET_SMOOTH_ZOOM_LOG_ZOOM_DELTA = 1;

        void configure(vkh::Core &core, vkh::SharedResource &sharedResource,
                       std::vector<vkh::DescriptorManager> &managers) override {
            vkh::DescriptorManager descManager;
            vkh::HostDataObjectManager hdm;
            hdm.reserve<glm::vec2>(TARGET_SMOOTH_ZOOM_POSITION_DELTA);
            hdm.reserve<double>(TARGET_SMOOTH_ZOOM_LOG_ZOOM_DELTA);
            auto uniform =
                    std::make_unique<vkh::Uniform>(core, std::move(hdm), vkh::BufferLocalization::BIDIRECTIONAL, false);
            descManager.appendUBO(BINDING_SMOOTH_ZOOM_UBO, STAGE, std::move(uniform));
            managers.emplace_back(std::move(descManager));
        }
    };

    struct DescEdgeGlow final : public vkh::DescriptorTemplate {
        static constexpr uint32_t ID = 15;
        static constexpr VkShaderStageFlags STAGE = VK_SHADER_STAGE_FRAGMENT_BIT;

        static constexpr uint32_t BINDING_UBO_EDGE_GLOW = 0;

        static constexpr uint32_t TARGET_EDGE_GLOW_STRENGTH = 0;
        static constexpr uint32_t TARGET_EDGE_GLOW_DEPTH = 1;
        static constexpr uint32_t TARGET_EDGE_GLOW_SHARPNESS = 2;
        static constexpr uint32_t TARGET_EDGE_GLOW_COLOR = 3;


        void configure(vkh::Core &core, vkh::SharedResource &sharedResource,
                       std::vector<vkh::DescriptorManager> &managers) override {
            auto bufferManager = vkh::HostDataObjectManager();
            bufferManager.reserve<float>(TARGET_EDGE_GLOW_STRENGTH);
            bufferManager.reserve<float>(TARGET_EDGE_GLOW_DEPTH);
            bufferManager.reserve<float>(TARGET_EDGE_GLOW_SHARPNESS);
            bufferManager.reserve<glm::vec3>(TARGET_EDGE_GLOW_COLOR, 16);
            auto ubo = std::make_unique<vkh::Uniform>(core, std::move(bufferManager),
                                                      vkh::BufferLocalization::BIDIRECTIONAL, true);
            auto descManager = vkh::DescriptorManager();
            descManager.appendUBO(BINDING_UBO_EDGE_GLOW, STAGE, std::move(ubo));
            managers.emplace_back(std::move(descManager));
        }
    };

    struct DescLightRays final : public vkh::DescriptorTemplate {
        static constexpr uint32_t ID = 16;
        static constexpr VkShaderStageFlags STAGE = VK_SHADER_STAGE_COMPUTE_BIT;

        static constexpr uint32_t BINDING_UBO_LIGHT_RAYS = 0;

        static constexpr uint32_t TARGET_LIGHT_RAYS_INTENSITY = 0;
        static constexpr uint32_t TARGET_LIGHT_RAYS_LENGTH = 1;
        static constexpr uint32_t TARGET_LIGHT_RAYS_DECAY = 2;
        static constexpr uint32_t TARGET_LIGHT_RAYS_CENTER = 3;


        void configure(vkh::Core &core, vkh::SharedResource &sharedResource,
                       std::vector<vkh::DescriptorManager> &managers) override {
            auto bufferManager = vkh::HostDataObjectManager();
            bufferManager.reserve<float>(TARGET_LIGHT_RAYS_INTENSITY);
            bufferManager.reserve<float>(TARGET_LIGHT_RAYS_LENGTH);
            bufferManager.reserve<float>(TARGET_LIGHT_RAYS_DECAY);
            bufferManager.reserve<glm::vec2>(TARGET_LIGHT_RAYS_CENTER, 8);
            auto ubo = std::make_unique<vkh::Uniform>(core, std::move(bufferManager),
                                                      vkh::BufferLocalization::BIDIRECTIONAL, false);
            auto descManager = vkh::DescriptorManager();
            descManager.appendUBO(BINDING_UBO_LIGHT_RAYS, STAGE, std::move(ubo));
            managers.emplace_back(std::move(descManager));
        }
    };

    struct DescToneMapping final : public vkh::DescriptorTemplate {
        static constexpr uint32_t ID = 17;
        static constexpr VkShaderStageFlags STAGE = VK_SHADER_STAGE_FRAGMENT_BIT;

        static constexpr uint32_t BINDING_UBO_TONE_MAPPING = 0;

        static constexpr uint32_t TARGET_TONE_MAPPING_KNEE = 0;


        void configure(vkh::Core &core, vkh::SharedResource &sharedResource,
                       std::vector<vkh::DescriptorManager> &managers) override {
            auto bufferManager = vkh::HostDataObjectManager();
            bufferManager.reserve<float>(TARGET_TONE_MAPPING_KNEE);
            auto ubo = std::make_unique<vkh::Uniform>(core, std::move(bufferManager),
                                                      vkh::BufferLocalization::BIDIRECTIONAL, false);
            auto descManager = vkh::DescriptorManager();
            descManager.appendUBO(BINDING_UBO_TONE_MAPPING, STAGE, std::move(ubo));
            managers.emplace_back(std::move(descManager));
        }
    };
} // namespace merutilm::rff2::SharedDescriptorTemplate
