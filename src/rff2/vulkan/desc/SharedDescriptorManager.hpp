//
// Created by Merutilm on 8/29/26.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "../../algorithm/AutoInterval.hpp"
#include "../../algorithm/IterationDistribution.hpp"
#include "../../settings/Settings.h"
#include "SharedDescriptorTemplate.hpp"
#include "vulkan-helper/engine/wrapped/DescriptorTemplateManager.hpp"
#include "vulkan-helper/util/BufferImageContextUtils.hpp"
#include "vulkan-helper/util/DescriptorUpdater.hpp"

namespace merutilm::rff2::SharedDescriptorManager {
#ifdef USE_EXPERIMENTAL_3D

    struct DescManagerCamera3D : vkh::DescriptorTemplateManager {

        using DescriptorTemplateManager::DescriptorTemplateManager;

        void set(const ShdFractal3DSettings &fractal3DSettings) const {
            using namespace SharedDescriptorTemplate;
            auto &cameraUBO = desc.get<vkh::Uniform>(0, DescCamera3D::BINDING_UBO_CAMERA);
            auto &cameraUBOHost = cameraUBO.getHostObject();

            const float altitudeRad = glm::radians(fractal3DSettings.altitude);
            const float rotationRad = glm::radians(fractal3DSettings.rotation);
            const float distance = fractal3DSettings.distance;
            const glm::vec3 cameraPos = {distance * std::cos(altitudeRad) * std::sin(rotationRad),
                                         distance * std::cos(altitudeRad) * -std::cos(rotationRad),
                                         distance * std::sin(altitudeRad)};
            const glm::mat4 view = glm::lookAt(cameraPos, glm::vec3(0.0f), glm::vec3(0, 0, 1));

            const auto &[w, h] = wc.getSwapchain().getSwapchainExtent();
            const float fov = 90.f;
            glm::mat4 proj =
                    glm::infinitePerspective(glm::radians(fov), static_cast<float>(w) / static_cast<float>(h), 0.01f);
            proj[1][1] *= -1;

            cameraUBOHost.set<glm::mat4>(DescCamera3D::TARGET_CAMERA_MODEL, glm::mat4{1.0f});
            cameraUBOHost.set<glm::mat4>(DescCamera3D::TARGET_CAMERA_VIEW, view);
            cameraUBOHost.set<glm::mat4>(DescCamera3D::TARGET_CAMERA_PROJ, proj);

            for (uint32_t i = 0; i < vkh::Constants::MAX_FRAMES_IN_FLIGHT; ++i) {
                cameraUBO.updateMF(i);
            }
        }
    };
#endif

    struct DescManagerTime : vkh::DescriptorTemplateManager {
        using DescriptorTemplateManager::DescriptorTemplateManager;

        void setTimeManually(const double time, const uint32_t frameIndex) const {
            using namespace SharedDescriptorTemplate;
            auto &timeBinding = desc.get<vkh::Uniform>(0, DescTime::BINDING_UBO_TIME);

            timeBinding.getHostObject().set(DescTime::TARGET_TIME_CURRENT, time);
            timeBinding.updateMF(frameIndex);
        }

        void setToCurrentTime(const uint32_t frameIndex) const { setTimeManually(wc.getWindow()->getTime(), frameIndex); }
    };
    struct DescManagerIteration : vkh::DescriptorTemplateManager {
    private:
        const vkh::BufferContext dummyBuffer;
        vkh::BufferContext modularBuffer = {};
        AutoIntervals autoIntervals = {};
        std::array<double, MODULAR_CHANNELS> autoIntervalPhases = {};
        std::vector<float> paletteStrengths = {};

    public:
        explicit DescManagerIteration(vkh::WindowContext &wc, vkh::Descriptor &desc) :
            DescriptorTemplateManager(wc, desc), dummyBuffer(getModularStorage().context) {}

        ~DescManagerIteration() { destroyModularBuffer(); }

        DescManagerIteration(const DescManagerIteration &) = delete;
        DescManagerIteration &operator=(const DescManagerIteration &) = delete;
        DescManagerIteration(DescManagerIteration &&) = delete;
        DescManagerIteration &operator=(DescManagerIteration &&) = delete;

        void cmdRefreshIterations(const vkh::CommandBuffer &commandBuffer, const vkh::BufferContext &src) const {
            vkh::BufferImageContextUtils::cmdCopyBuffer(commandBuffer, src, getResultIterationBuffer());
        }

        /** Copies the single channel to the modular iteration buffer. */
        void cmdRefreshModular(const vkh::CommandBuffer &commandBuffer, const vkh::BufferContext &src,
                               const size_t channel) const {
            const VkBufferCopy region = {
                    .srcOffset = 0, .dstOffset = channel * src.bufferSize, .size = src.bufferSize};
            vkCmdCopyBuffer(commandBuffer.getCommandBufferHandle(), src.buffer, getModularIterationBuffer().buffer, 1,
                            &region);
        }

        [[nodiscard]] const vkh::BufferContext &getModularIterationBuffer() const {
            return getModularStorage().context;
        }


        [[nodiscard]] const vkh::BufferContext &getResultIterationBuffer() const {
            using namespace SharedDescriptorTemplate;
            auto &iterSSBO = desc.get<vkh::ShaderStorage>(0, DescIteration::BINDING_SSBO_ITERATION_MATRIX);
            return iterSSBO.getBufferContext();
        }

        void zeroIterationBuffer(vkh::CommandPool &commandPool) const {
            using namespace SharedDescriptorTemplate;
            auto &iterSSBO = desc.get<vkh::ShaderStorage>(0, DescIteration::BINDING_SSBO_ITERATION_MATRIX);
            auto &iterSSBOHost = iterSSBO.getHostObject();

            iterSSBOHost.reset(DescIteration::TARGET_SSBO_LOG_ITERATION_BUFFER);
            iterSSBO.reloadBuffer();
            vkh::BufferImageContextUtils::localize(commandPool, iterSSBO.getBufferContext());

            vkh::DescriptorUpdateQueue queue = vkh::DescriptorUpdater::createQueue();
            for (uint32_t i = 0; i < vkh::Constants::MAX_FRAMES_IN_FLIGHT; ++i) {
                desc.queue(queue, i, {}, {DescIteration::BINDING_SSBO_ITERATION_MATRIX});
            }
            vkh::DescriptorUpdater::write(wc.core.getLogicalDevice().getLogicalDeviceHandle(), queue);
        }

        void resetIterationBuffer(vkh::CommandPool &commandPool, const uint32_t width, const uint32_t height) const {
            using namespace SharedDescriptorTemplate;
            auto &iterUBO = desc.get<vkh::Uniform>(0, DescIteration::BINDING_UBO_ITERATION_INFO);
            auto &iterUBOHost = iterUBO.getHostObject();
            auto &iterSSBO = desc.get<vkh::ShaderStorage>(0, DescIteration::BINDING_SSBO_ITERATION_MATRIX);
            auto &iterSSBOHost = iterSSBO.getHostObject();

            iterUBOHost.set<glm::uvec2>(DescIteration::TARGET_UBO_ITERATION_EXTENT, {width, height});
            iterUBO.update(DescIteration::TARGET_UBO_ITERATION_EXTENT);

            if (iterSSBOHost.getElementCount(DescIteration::TARGET_SSBO_LOG_ITERATION_BUFFER) == width * height) return;
            iterSSBOHost.resizeArray<double>(DescIteration::TARGET_SSBO_LOG_ITERATION_BUFFER, width * height);
            iterSSBO.reloadBuffer();
            vkh::BufferImageContextUtils::localize(commandPool, iterSSBO.getBufferContext());
            writeBinding(DescIteration::BINDING_SSBO_ITERATION_MATRIX);
        }

        /**
         * The log-iterations are kept. The dummy buffer is bound if there are no channels.
         * @return true if the buffer is reallocated, all channels must be uploaded again
         */
        bool resetModularBuffer(const uint32_t width, const uint32_t height, const size_t channels) {
            using namespace SharedDescriptorTemplate;
            const VkDeviceSize size = static_cast<VkDeviceSize>(width) * height * channels * sizeof(double);
            if (modularBuffer.bufferSize == size) return false;

            destroyModularBuffer();
            if (size > 0) {
                modularBuffer = vkh::BufferContext::createContext(
                        wc.core, {.size = size,
                                  .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT |
                                           VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                  .properties = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT});
                getModularStorage().context = modularBuffer;
            }
            writeBinding(DescIteration::BINDING_SSBO_MODULAR_ITERATION);
            return true;
        }

        /** The shader uses the modular iterations only if the length is the same as its own setting. */
        void setModularLengths(const ModularLengths &lengths) const {
            using namespace SharedDescriptorTemplate;
            auto &iterUBO = desc.get<vkh::Uniform>(0, DescIteration::BINDING_UBO_ITERATION_INFO);
            for (uint32_t i = 0; i < MODULAR_CHANNELS; ++i) {
                const uint32_t target = DescIteration::TARGET_UBO_ITERATION_MODULAR_LENGTHS + i;
                iterUBO.getHostObject().set<double>(target, lengths[i]);
                iterUBO.update(target);
            }
        }

        /**
         * The gradients and the picked periods are relative to these values. Both of them are 0 if no levels are omitted.
         * @param logUnit log10 of HNREPeriodMat::getUnit()
         * @param skippedLoops see PaletteLayerIteration::getSkippedLoops()
         */
        void setIterationUnit(const double logUnit, const size_t skippedLoops) const {
            using namespace SharedDescriptorTemplate;
            auto &iterUBO = desc.get<vkh::Uniform>(0, DescIteration::BINDING_UBO_ITERATION_INFO);
            iterUBO.getHostObject().set<double>(DescIteration::TARGET_UBO_ITERATION_LOG_UNIT, logUnit);
            iterUBO.getHostObject().set<double>(DescIteration::TARGET_UBO_ITERATION_SKIPPED_LOOPS,
                                                static_cast<double>(skippedLoops));
            iterUBO.update(DescIteration::TARGET_UBO_ITERATION_LOG_UNIT);
            iterUBO.update(DescIteration::TARGET_UBO_ITERATION_SKIPPED_LOOPS);
        }

        [[nodiscard]] const AutoIntervals &getAutoIntervals() const { return autoIntervals; }

        /**
         * The animation is (time * speed / length), so it jumps if only the length is changed.
         * The difference is accumulated to the phase to keep the current color.
         */
        void setAutoIntervals(const AutoIntervals &intervals, const AutoIntervalSources &sources, const double time) {
            using namespace SharedDescriptorTemplate;
            auto &iterUBO = desc.get<vkh::Uniform>(0, DescIteration::BINDING_UBO_ITERATION_INFO);
            auto &iterUBOHost = iterUBO.getHostObject();

            for (uint32_t i = 0; i < MODULAR_CHANNELS; ++i) {
                const AutoInterval &interval = intervals[i];
                const double previousLength = autoIntervals[i].length;
                const double offset = time * sources[i].animationSpeed;
                double &phase = autoIntervalPhases[i];
                if (sources[i].animationSpeed == 0 || !interval.isActive()) {
                    phase = 0;
                } else if (autoIntervals[i].isActive() && interval.length != previousLength) {
                    phase = std::fmod(phase + offset / interval.length - offset / previousLength, sources[i].period);
                }

                setAutoInterval(iterUBOHost, i, interval, phase, sources[i].period);
            }
            iterUBOHost.set<double>(DescIteration::TARGET_UBO_ITERATION_EDGE_GLOW_LENGTH, intervals.edgeGlow.length);
            autoIntervals = intervals;
            iterUBO.update();
        }

        /**
         * The rank is used instead of the interval if the distribution is not empty.
         * @param modular whether the values of the distribution are generated by the modular iteration
         */
        void setPaletteDistribution(const IterationDistribution &distribution, const bool modular,
                                    const ShdPaletteSettings &palette) const {
            using namespace SharedDescriptorTemplate;
            auto &iterUBO = desc.get<vkh::Uniform>(0, DescIteration::BINDING_UBO_ITERATION_INFO);
            auto &iterUBOHost = iterUBO.getHostObject();
            const auto points = distribution.getTable();
            iterUBOHost.set<uint32_t>(DescIteration::TARGET_UBO_ITERATION_RANK_POINTS,
                                      palette.isEqualized() ? static_cast<uint32_t>(points.size()) : 0);
            iterUBOHost.set<uint32_t>(DescIteration::TARGET_UBO_ITERATION_RANK_MODULAR, modular ? 1 : 0);
            iterUBOHost.set<double>(DescIteration::TARGET_UBO_ITERATION_RANK_CYCLES,
                                    palette.autoIntervalCycles);
            iterUBOHost.set<glm::dvec2>(DescIteration::TARGET_UBO_ITERATION_RANKS, points);
            iterUBO.update();
        }

        /**
         * The color of the palette is mixed with the color of the next one. Must be called after setAutoIntervals() and
         * setPaletteDistribution(), because the settings of them are shared.
         * @param ratio only the next palette is displayed if it is 1
         * @param period see AutoIntervalSource
         */
        void setNextPalette(const IterationDistribution &distribution, const AutoInterval &interval,
                            const double ratio, const double period) const {
            using namespace SharedDescriptorTemplate;
            auto &iterUBO = desc.get<vkh::Uniform>(0, DescIteration::BINDING_UBO_ITERATION_INFO);
            auto &iterUBOHost = iterUBO.getHostObject();
            const auto points = distribution.getTable();
            setAutoInterval(iterUBOHost, NEXT_PALETTE_CHANNEL, interval,
                            autoIntervalPhases[static_cast<size_t>(ModularChannel::PALETTE)], period);
            iterUBOHost.set<double>(DescIteration::TARGET_UBO_ITERATION_NEXT_PALETTE_RATIO, ratio);
            iterUBOHost.set<uint32_t>(DescIteration::TARGET_UBO_ITERATION_NEXT_RANK_POINTS,
                                      static_cast<uint32_t>(points.size()));
            iterUBOHost.set<glm::dvec2>(DescIteration::TARGET_UBO_ITERATION_NEXT_RANKS, points);
            iterUBO.update();
        }

        [[nodiscard]] const std::vector<float> &getPaletteStrengths() const { return paletteStrengths; }

        /**
         * Sets how strongly each layer of the palette is mixed. See PaletteDistribution::createStrengths()
         * @param nextStrengths used by the next palette, empty if it is not used
         */
        void setPaletteStrengths(std::vector<float> strengths, const std::vector<float> &nextStrengths = {}) {
            using namespace SharedDescriptorTemplate;
            auto &iterUBO = desc.get<vkh::Uniform>(0, DescIteration::BINDING_UBO_ITERATION_INFO);
            auto &iterUBOHost = iterUBO.getHostObject();
            const auto set = [&iterUBOHost](const uint32_t target, const std::vector<float> &values) {
                std::vector<glm::vec4> packed(Constants::Fractal::MAX_PALETTE_LAYERS / 4);
                for (size_t i = 0; i < values.size(); ++i) {
                    packed[i / 4][static_cast<int>(i % 4)] = values[i];
                }
                iterUBOHost.set<glm::vec4>(target, packed);
            };
            set(DescIteration::TARGET_UBO_ITERATION_STRENGTHS, strengths);
            set(DescIteration::TARGET_UBO_ITERATION_NEXT_STRENGTHS, nextStrengths);
            iterUBO.update();
            paletteStrengths = std::move(strengths);
        }

        void applyLogMaxIteration() const {
            using namespace SharedDescriptorTemplate;
            const auto &iterUBO = desc.get<vkh::Uniform>(0, DescIteration::BINDING_UBO_ITERATION_INFO);
            iterUBO.update();
        }


        void setLogMaxIteration(const double maxIteration) const {
            using namespace SharedDescriptorTemplate;
            auto &iterUBO = desc.get<vkh::Uniform>(0, DescIteration::BINDING_UBO_ITERATION_INFO);

            iterUBO.getHostObject().set<double>(DescIteration::TARGET_UBO_ITERATION_LOG_MAX, maxIteration);
        }

    private:
        static void setAutoInterval(vkh::HostDataObject &iterUBOHost, const size_t channel, const AutoInterval &interval,
                                    const double phase, const double period) {
            using namespace SharedDescriptorTemplate;
            const uint32_t target = DescIteration::TARGET_UBO_ITERATION_AUTO_INTERVALS +
                                    static_cast<uint32_t>(channel) * DescIteration::AUTO_ELEMENTS;
            iterUBOHost.set<double>(target + DescIteration::AUTO_LENGTH, interval.length);
            iterUBOHost.set<double>(target + DescIteration::AUTO_LOG_START, interval.logStart);
            iterUBOHost.set<double>(target + DescIteration::AUTO_MODULAR_START, interval.modularStart);
            iterUBOHost.set<double>(target + DescIteration::AUTO_PHASE, std::fmod(phase + interval.phase, period));
        }

        [[nodiscard]] vkh::ExternShaderStorage &getModularStorage() const {
            using namespace SharedDescriptorTemplate;
            return desc.get<vkh::ExternShaderStorage>(0, DescIteration::BINDING_SSBO_MODULAR_ITERATION);
        }

        void destroyModularBuffer() {
            if (modularBuffer.buffer == VK_NULL_HANDLE) return;
            wc.core.getLogicalDevice().waitDeviceIdle();
            getModularStorage().context = dummyBuffer;
            vkh::BufferContext::destroyContext(wc.core, modularBuffer);
            modularBuffer = {};
        }

        void writeBinding(const uint32_t binding) const {
            vkh::DescriptorUpdateQueue queue = vkh::DescriptorUpdater::createQueue();
            for (uint32_t i = 0; i < vkh::Constants::MAX_FRAMES_IN_FLIGHT; ++i) {
                desc.queue(queue, i, {}, {binding});
            }
            vkh::DescriptorUpdater::write(wc.core.getLogicalDevice().getLogicalDeviceHandle(), queue);
        }
    };
    struct DescManagerPalette : vkh::DescriptorTemplateManager {
        using DescriptorTemplateManager::DescriptorTemplateManager;

        void set(const ShdPaletteSettings &palette) const {
            using namespace SharedDescriptorTemplate;
            auto &paletteSSBO = desc.get<vkh::ShaderStorage>(0, DescPalette::BINDING_SSBO_PALETTE);
            auto &paletteSSBOHost = paletteSSBO.getHostObject();

            const auto paletteLength = static_cast<uint32_t>(palette.colors.size());

            std::vector<ShdPaletteLayer> layers = palette.createLayers();
            for (size_t i = 0; i < layers.size(); ++i) {
                // the powers of the same level are consecutive
                const bool shared = i > 0 && layers[i].level == layers[i - 1].level;
                layers[i].averageColor = shared ? layers[i - 1].averageColor : palette.calcAverageColor(layers[i].level);
            }

            paletteSSBOHost.set<uint32_t>(DescPalette::TARGET_PALETTE_LAYER_COUNT, static_cast<uint32_t>(layers.size()));
            paletteSSBOHost.set<ShdPaletteLayer>(DescPalette::TARGET_PALETTE_LAYERS, layers);
            paletteSSBOHost.set<float>(DescPalette::TARGET_PALETTE_INTERVAL, palette.iterationInterval);
            paletteSSBOHost.set<uint32_t>(DescPalette::TARGET_PALETTE_SMOOTHING,
                                          static_cast<uint32_t>(palette.iterationColoring));
            paletteSSBOHost.set<uint32_t>(DescPalette::TARGET_PALETTE_SINGLE_SMOOTHING,
                                          static_cast<uint32_t>(palette.singleIterationColoring));
            paletteSSBOHost.set<float>(DescPalette::TARGET_PALETTE_ANIMATION_SPEED, palette.animationSpeed);
            paletteSSBOHost.set<uint32_t>(DescPalette::TARGET_PALETTE_FADED_BY_PIXEL, palette.isFadedByPixel() ? 1 : 0);
            paletteSSBOHost.set<uint32_t>(DescPalette::TARGET_PALETTE_PICKED_BY_PIXEL,
                                          palette.isPickedByPixel() ? 1 : 0);
            paletteSSBOHost.set<uint32_t>(DescPalette::TARGET_PALETTE_LOOPED, palette.isLooped() ? 1 : 0);
            paletteSSBOHost.set<float>(DescPalette::TARGET_PALETTE_LOG_VISIBLE_BEGIN, std::log10(palette.visibleBegin));
            paletteSSBOHost.set<float>(DescPalette::TARGET_PALETTE_LOG_VISIBLE_END, std::log10(palette.visibleEnd));
            paletteSSBOHost.set<float>(DescPalette::TARGET_PALETTE_LOG_HIDDEN_BEGIN, std::log10(palette.hiddenBegin));
            paletteSSBOHost.set<float>(DescPalette::TARGET_PALETTE_LOG_HIDDEN_END, std::log10(palette.hiddenEnd));
            paletteSSBOHost.set<glm::vec4>(DescPalette::TARGET_PALETTE_INTERIOR, palette.interiorColor);
            paletteSSBOHost.resizeArray<glm::vec4>(DescPalette::TARGET_PALETTE_COLORS, paletteLength);
            paletteSSBOHost.set<glm::vec4>(DescPalette::TARGET_PALETTE_COLORS, palette.colors);
            paletteSSBO.reloadBuffer();
            paletteSSBO.update();
            vkh::BufferImageContextUtils::localize(wc.getCommandPool(), paletteSSBO.getBufferContext());

            vkh::DescriptorUpdateQueue queue = vkh::DescriptorUpdater::createQueue();
            for (uint32_t i = 0; i < vkh::Constants::MAX_FRAMES_IN_FLIGHT; ++i) {
                desc.queue(queue, i, {}, {DescPalette::BINDING_SSBO_PALETTE});
            }
            vkh::DescriptorUpdater::write(wc.core.getLogicalDevice().getLogicalDeviceHandle(), queue);
        }
    };
    struct DescManagerStripe : vkh::DescriptorTemplateManager {
        using DescriptorTemplateManager::DescriptorTemplateManager;

        void set(const ShdStripeSettings &stripe) const {
            using namespace SharedDescriptorTemplate;
            auto &stripeUBO = desc.get<vkh::Uniform>(0, DescStripe::BINDING_UBO_STRIPE);
            auto &stripeUBOHost = stripeUBO.getHostObject();
            stripeUBOHost.set(DescStripe::TARGET_STRIPE_TYPE, static_cast<uint32_t>(stripe.stripeType));
            stripeUBOHost.set(DescStripe::TARGET_STRIPE_FIRST_INTERVAL, stripe.firstInterval);
            stripeUBOHost.set(DescStripe::TARGET_STRIPE_SECOND_INTERVAL, stripe.secondInterval);
            stripeUBOHost.set(DescStripe::TARGET_STRIPE_OPACITY, stripe.opacity);
            stripeUBOHost.set(DescStripe::TARGET_STRIPE_OFFSET, stripe.offset);
            stripeUBOHost.set(DescStripe::TARGET_STRIPE_ANIMATION_SPEED, stripe.animationSpeed);
            stripeUBOHost.set(DescStripe::TARGET_STRIPE_ITERATION_COLORING, stripe.iterationColoring);
            stripeUBOHost.set(DescStripe::TARGET_STRIPE_LINE_WIDTH, stripe.lineWidth);
            stripeUBO.update();
        }
    };
    struct DescManagerFractalSurface : vkh::DescriptorTemplateManager {
        using DescriptorTemplateManager::DescriptorTemplateManager;

        void set(const ShdSurfaceSettings &surface, const float mouseAdditionalZoom, const glm::vec2 mouseZoomOffset, const uint32_t frameIndex) const {
            using namespace SharedDescriptorTemplate;
            auto &surfaceUBO = desc.get<vkh::Uniform>(0, DescFractalSurface::BINDING_UBO_SURFACE);
            auto &surfaceUBOHost = surfaceUBO.getHostObject();
            surfaceUBOHost.set<float>(DescFractalSurface::TARGET_SURFACE_DEPTH, surface.depth * mouseAdditionalZoom);
            surfaceUBOHost.set<float>(DescFractalSurface::TARGET_SURFACE_SHADOW_BRIGHTNESS, surface.shadowBrightness);
            surfaceUBOHost.set<float>(DescFractalSurface::TARGET_SURFACE_SHADOW_OPACITY, surface.shadowOpacity);
            surfaceUBOHost.set<float>(DescFractalSurface::TARGET_SURFACE_LIGHT_ZENITH, surface.lightZenith);
            surfaceUBOHost.set<float>(DescFractalSurface::TARGET_SURFACE_LIGHT_AZIMUTH, surface.lightAzimuth);
            surfaceUBOHost.set<float>(DescFractalSurface::TARGET_SURFACE_LIGHT_SHARPNESS, surface.lightSharpness);
            surfaceUBOHost.set<float>(DescFractalSurface::TARGET_SURFACE_LIGHT_STRENGTH, surface.lightStrength);
            surfaceUBOHost.set<float>(DescFractalSurface::TARGET_SURFACE_DISTORTION_STRENGTH, surface.distortionStrength * mouseAdditionalZoom);
            surfaceUBOHost.set<float>(DescFractalSurface::TARGET_SURFACE_REFLECTION_RATIO, surface.reflectionRatio);
            surfaceUBOHost.set<float>(DescFractalSurface::TARGET_SURFACE_REFRACTION_RATIO, surface.refractionRatio);
            surfaceUBOHost.set<float>(DescFractalSurface::TARGET_SURFACE_WAVE_FREQUENCY, surface.waveFrequency / mouseAdditionalZoom);
            surfaceUBOHost.set<glm::vec2>(DescFractalSurface::TARGET_SURFACE_WAVE_OFFSET, surface.waveOffset * mouseAdditionalZoom + mouseZoomOffset);
            surfaceUBOHost.set<float>(DescFractalSurface::TARGET_SURFACE_WAVE_SPEED, surface.waveSpeed);
            surfaceUBOHost.set<float>(DescFractalSurface::TARGET_SURFACE_WAVE_STRENGTH, surface.waveStrength);
            surfaceUBOHost.set<float>(DescFractalSurface::TARGET_SURFACE_IRIDESCENCE_STRENGTH, surface.iridescenceStrength);
            surfaceUBOHost.set<float>(DescFractalSurface::TARGET_SURFACE_IRIDESCENCE_THICKNESS, surface.iridescenceThickness);
            surfaceUBOHost.set<float>(DescFractalSurface::TARGET_SURFACE_IRIDESCENCE_VARIATION, surface.iridescenceVariation);
            surfaceUBOHost.set<float>(DescFractalSurface::TARGET_SURFACE_METALLIC_STRENGTH, surface.metallicStrength);
            surfaceUBOHost.set<float>(DescFractalSurface::TARGET_SURFACE_METALLIC_ROUGHNESS, surface.metallicRoughness);
            surfaceUBO.updateMF(frameIndex);
        }
    };
    struct DescManagerEdgeGlow : vkh::DescriptorTemplateManager {
        using DescriptorTemplateManager::DescriptorTemplateManager;

        void set(const ShdEdgeGlowSettings &edgeGlow, const float mouseAdditionalZoom, const uint32_t frameIndex) const {
            using namespace SharedDescriptorTemplate;
            auto &edgeGlowUBO = desc.get<vkh::Uniform>(0, DescEdgeGlow::BINDING_UBO_EDGE_GLOW);
            auto &edgeGlowUBOHost = edgeGlowUBO.getHostObject();
            edgeGlowUBOHost.set<float>(DescEdgeGlow::TARGET_EDGE_GLOW_STRENGTH, edgeGlow.strength);
            edgeGlowUBOHost.set<float>(DescEdgeGlow::TARGET_EDGE_GLOW_DEPTH, edgeGlow.depth * mouseAdditionalZoom);
            edgeGlowUBOHost.set<float>(DescEdgeGlow::TARGET_EDGE_GLOW_SHARPNESS, edgeGlow.sharpness);
            edgeGlowUBOHost.set<glm::vec3>(DescEdgeGlow::TARGET_EDGE_GLOW_COLOR, edgeGlow.color);
            edgeGlowUBO.updateMF(frameIndex);
        }
    };
    struct DescManagerColor : vkh::DescriptorTemplateManager {
        using DescriptorTemplateManager::DescriptorTemplateManager;
        void set(const ShdColorSettings &color) const {
            using namespace SharedDescriptorTemplate;
            auto &colorUBO = desc.get<vkh::Uniform>(0, DescColor::BINDING_UBO_COLOR);
            auto &colorUBOHost = colorUBO.getHostObject();
            colorUBOHost.set<float>(DescColor::TARGET_COLOR_GAMMA, color.gamma);
            colorUBOHost.set<float>(DescColor::TARGET_COLOR_EXPOSURE, color.exposure);
            colorUBOHost.set<float>(DescColor::TARGET_COLOR_HUE, color.hue);
            colorUBOHost.set<float>(DescColor::TARGET_COLOR_SATURATION, color.saturation);
            colorUBOHost.set<float>(DescColor::TARGET_COLOR_BRIGHTNESS, color.brightness);
            colorUBOHost.set<float>(DescColor::TARGET_COLOR_CONTRAST, color.contrast);
            colorUBO.update();
        }
    };
    struct DescManagerFog : vkh::DescriptorTemplateManager {
        using DescriptorTemplateManager::DescriptorTemplateManager;

        void set(const ShdFogSettings &fog) const {
            using namespace SharedDescriptorTemplate;
            auto &fogUBO = desc.get<vkh::Uniform>(0, DescFog::BINDING_UBO_FOG);
            auto &fogUBOHost = fogUBO.getHostObject();
            fogUBOHost.set<float>(DescFog::TARGET_FOG_RADIUS, fog.radius);
            fogUBOHost.set<float>(DescFog::TARGET_FOG_OPACITY, fog.opacity);
            fogUBO.update();
        }
    };
    struct DescManagerBloom : vkh::DescriptorTemplateManager {
        using DescriptorTemplateManager::DescriptorTemplateManager;

        void set(const ShdBloomSettings &bloom) const {
            using namespace SharedDescriptorTemplate;
            auto &bloomUBO = desc.get<vkh::Uniform>(0, DescBloom::BINDING_UBO_BLOOM);
            auto &bloomUBOHost = bloomUBO.getHostObject();

            if (bloomUBO.getBufferContext().localized) {
                vkh::BufferImageContextUtils::expose(wc.getCommandPool(), bloomUBO.getBufferContext());
            }

            bloomUBOHost.set<float>(DescBloom::TARGET_BLOOM_THRESHOLD, bloom.threshold);
            bloomUBOHost.set<float>(DescBloom::TARGET_BLOOM_RADIUS, bloom.radius);
            bloomUBOHost.set<float>(DescBloom::TARGET_BLOOM_SOFTNESS, bloom.softness);
            bloomUBOHost.set<float>(DescBloom::TARGET_BLOOM_INTENSITY, bloom.intensity);
            bloomUBOHost.set<float>(DescBloom::TARGET_BLOOM_SATURATION, bloom.saturation);
            bloomUBO.update();
            vkh::BufferImageContextUtils::localize(wc.getCommandPool(), bloomUBO.getBufferContext());
            vkh::DescriptorUpdateQueue queue = vkh::DescriptorUpdater::createQueue();
            for (uint32_t i = 0; i < vkh::Constants::MAX_FRAMES_IN_FLIGHT; ++i) {
                desc.queue(queue, i, {}, {DescBloom::BINDING_UBO_BLOOM});
            }
            vkh::DescriptorUpdater::write(wc.core.getLogicalDevice().getLogicalDeviceHandle(), queue);
        }
    };
    struct DescManagerLightRays : vkh::DescriptorTemplateManager {
        using DescriptorTemplateManager::DescriptorTemplateManager;

        void set(const ShdLightRaysSettings &lightRays) const {
            using namespace SharedDescriptorTemplate;
            auto &lightRaysUBO = desc.get<vkh::Uniform>(0, DescLightRays::BINDING_UBO_LIGHT_RAYS);
            auto &lightRaysUBOHost = lightRaysUBO.getHostObject();
            lightRaysUBOHost.set<float>(DescLightRays::TARGET_LIGHT_RAYS_INTENSITY, lightRays.intensity);
            lightRaysUBOHost.set<float>(DescLightRays::TARGET_LIGHT_RAYS_LENGTH, lightRays.length);
            lightRaysUBOHost.set<float>(DescLightRays::TARGET_LIGHT_RAYS_DECAY, lightRays.decay);
            lightRaysUBOHost.set<glm::vec2>(DescLightRays::TARGET_LIGHT_RAYS_CENTER, lightRays.center);
            lightRaysUBO.update();
        }
    };
    struct DescManagerToneMapping : vkh::DescriptorTemplateManager {
        using DescriptorTemplateManager::DescriptorTemplateManager;

        void set(const ShdToneMappingSettings &toneMapping) const {
            using namespace SharedDescriptorTemplate;
            auto &toneMappingUBO = desc.get<vkh::Uniform>(0, DescToneMapping::BINDING_UBO_TONE_MAPPING);
            auto &toneMappingUBOHost = toneMappingUBO.getHostObject();
            toneMappingUBOHost.set<float>(DescToneMapping::TARGET_TONE_MAPPING_KNEE, toneMapping.knee);
            toneMappingUBO.update();
        }
    };
    struct DescManagerNoiseReduction : vkh::DescriptorTemplateManager {
        using DescriptorTemplateManager::DescriptorTemplateManager;

        void set(const ShdNoiseReductionSettings &noiseReduction) const {
            using namespace SharedDescriptorTemplate;
            auto &noiseUBO = desc.get<vkh::Uniform>(0, DescNoiseReduction::BINDING_UBO_NOISE_REDUCTION);
            auto &interUBOHost = noiseUBO.getHostObject();
            interUBOHost.set<bool>(DescNoiseReduction::TARGET_NOISE_REDUCTION_USE, noiseReduction.use);
            interUBOHost.set<uint32_t>(DescNoiseReduction::TARGET_NOISE_REDUCTION_SIMILAR_COUNT_THRESHOLD,
                                       noiseReduction.similarCountThreshold);
            interUBOHost.set<float>(DescNoiseReduction::TARGET_NOISE_REDUCTION_DIFFERENCE_THRESHOLD,
                                    noiseReduction.differenceThreshold);
            noiseUBO.update();
        }
    };
    struct DescManagerVideo : vkh::DescriptorTemplateManager {
        using DescriptorTemplateManager::DescriptorTemplateManager;

        void setCurrentFrame(const double currentFrame, const uint32_t frameIndex) const {
            using namespace SharedDescriptorTemplate;
            auto &vidUBO = desc.get<vkh::Uniform>(0, DescVideo::BINDING_UBO_VIDEO);
            auto &vidUBOHost = vidUBO.getHostObject();
            vidUBOHost.set<double>(DescVideo::TARGET_VIDEO_CURRENT_FRAME, currentFrame);
            vidUBO.updateMF(frameIndex);
        }


        void setDefaultZoomIncrement(const double defaultZoomIncrement) const {
            using namespace SharedDescriptorTemplate;
            auto &vidUBO = desc.get<vkh::Uniform>(0, DescVideo::BINDING_UBO_VIDEO);
            auto &vidUBOHost = vidUBO.getHostObject();
            vidUBOHost.set<double>(DescVideo::TARGET_VIDEO_DEFAULT_ZOOM_INCREMENT, defaultZoomIncrement);
            for (uint32_t i = 0; i < vkh::Constants::MAX_FRAMES_IN_FLIGHT; ++i) {
                vidUBO.updateMF(i);
            }
        }
    };
#ifdef USE_EXPERIMENTAL_3D

    struct DescManagerFractal3D : vkh::DescriptorTemplateManager {

        using DescriptorTemplateManager::DescriptorTemplateManager;
        void set(const ShdFractal3DSettings &fractal3DSettings) const {
            using namespace SharedDescriptorTemplate;
            auto &f3dUBO = desc.get<vkh::Uniform>(0, DescFractal3D::BINDING_UBO_F3D);
            auto &f3dUBOHost = f3dUBO.getHostObject();

            const float rotationRad = glm::radians(fractal3DSettings.rotation);

            f3dUBOHost.set<float>(DescFractal3D::TARGET_F3D_BASE_ITERATION, fractal3DSettings.baseIteration);
            f3dUBOHost.set<float>(DescFractal3D::TARGET_F3D_DEPTH_DIVISOR, fractal3DSettings.depthDivisor);
            f3dUBOHost.set<float>(DescFractal3D::TARGET_F3D_ROTATION, rotationRad);

            f3dUBO.update();
        }
    };
#endif

    struct DescManagerBatchResult : vkh::DescriptorTemplateManager {
        using DescriptorTemplateManager::DescriptorTemplateManager;


        void resizeBatchResultBuffer(vkh::CommandPool &commandPool, const uint32_t width, const uint32_t height) const {
            using namespace SharedDescriptorTemplate;
            auto &batchResultSSBO = desc.get<vkh::ShaderStorage>(0, DescBatchResult::BINDING_BATCH_RESULT_SSBO);
            auto &batchResultSSBOHost = batchResultSSBO.getHostObject();

            if (batchResultSSBOHost.getElementCount(DescBatchResult::BINDING_BATCH_RESULT_SSBO) == width * height) return;
            batchResultSSBOHost.resizeArray<uint32_t>(DescBatchResult::BINDING_BATCH_RESULT_SSBO, width * height);
            batchResultSSBO.reloadBuffer();
            vkh::BufferImageContextUtils::localize(commandPool, batchResultSSBO.getBufferContext());

            vkh::DescriptorUpdateQueue queue = vkh::DescriptorUpdater::createQueue();
            for (uint32_t i = 0; i < vkh::Constants::MAX_FRAMES_IN_FLIGHT; ++i) {
                desc.queue(queue, i, {}, {DescBatchResult::BINDING_BATCH_RESULT_SSBO});
            }
            vkh::DescriptorUpdater::write(wc.core.getLogicalDevice().getLogicalDeviceHandle(), queue);
        }

        [[nodiscard]] const vkh::BufferContext &getBatchResultBuffer() const {
            using namespace SharedDescriptorTemplate;
            return desc.get<vkh::ShaderStorage>(0, DescBatchResult::BINDING_BATCH_RESULT_SSBO).getBufferContext();
        }
    };
    struct DescManagerSmoothZoom : vkh::DescriptorTemplateManager {
        using DescriptorTemplateManager::DescriptorTemplateManager;

        void reset() const { set(glm::vec2(0.0f, 0.0f), 0.0f); }

        void set(const glm::vec2 &positionDelta, const double logZoomDelta) const {

            using namespace SharedDescriptorTemplate;
            auto &smoothZoomUBO = desc.get<vkh::Uniform>(0, DescSmoothZoom::BINDING_SMOOTH_ZOOM_UBO);
            vkh::HostDataObject &smoothZoomUBOHost = smoothZoomUBO.getHostObject();
            smoothZoomUBOHost.set(DescSmoothZoom::TARGET_SMOOTH_ZOOM_POSITION_DELTA, positionDelta);
            smoothZoomUBOHost.set(DescSmoothZoom::TARGET_SMOOTH_ZOOM_LOG_ZOOM_DELTA, logZoomDelta);
            smoothZoomUBO.update();
        }
    };


} // namespace merutilm::rff2::SharedDescriptorManager
