//
// Created by Merutilm on 2025-08-08.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once

#include <atomic>

#include <vulkan-helper/Application.hpp>
#include <vulkan-helper/engine/executor/ScopedCommandBufferExecutor.hpp>

#include "ComputeShaderRenderManager.hpp"
#include "CursorManager.hpp"
#include "RFF2Renderer.hpp"
#include "UpdateRequests.hpp"
#include "VideoKeyframeProgressInfo.hpp"
#include "VideoProgressInfo.hpp"
#include "ZoomAnimationInfo.hpp"
#include "ui/BottomPanel.hpp"
#include "ui/SettingsPanel.hpp"

#include "../algorithm/MB2Locator.hpp"
#include "../algorithm/MB2Perturbator.h"
#include "../algorithm/PixelIterationBuffer.hpp"
#include "../data/MB2RenderData.hpp"
#include "../data/ReferenceData.hpp"
#include "../io/RFFDynamicMapBinary.hpp"
#include "../parallel/BackgroundThreads.h"
#include "../parallel/ParallelDispatcher.h"
#include "../preset/Presets.hpp"
#include "../settings/Settings.h"
#include "../vulkan/desc/SharedDescriptorStorage.hpp"

namespace merutilm::rff2 {
    class RFF2 final : public vkh::Application {

        ParallelRenderState state = {};

        Settings settings = genDefaultSettings();
        UpdateRequests requests = {};
        RFF2Renderer *renderer = nullptr;

        SettingsPanel settingsPanel = {};
        BottomPanel bottomPanel = {};

        std::atomic<bool> recomputeFirstRefresh = false;
        std::atomic<bool> updateFractalFrame = false;

        std::shared_ptr<MB2RenderDataBase> renderData = nullptr;
        std::unique_ptr<CachedMemoryPool> memoryPool = nullptr;
        std::unique_ptr<CursorManager> cursorManager = nullptr;
        std::unique_ptr<ComputeShaderRenderManager> computeShaderManager = nullptr;

        ZoomAnimationInfo zoomAnimationInfo;
        VideoKeyframeProgressInfo videoKeyframeProgressInfo = {};
        VideoProgressInfo videoProgressInfo = {};
        BackgroundThreads backgroundThreads = BackgroundThreads();

    public:
        explicit RFF2(vkh::ApplicationCreateInfo info, vkh::WindowInitializerSettings wic) :
            Application(std::move(info), std::move(wic)) {}

        ~RFF2() override = default;

        RFF2(const RFF2 &) = delete;

        RFF2 &operator=(const RFF2 &) = delete;

        RFF2(RFF2 &&) = delete;

        RFF2 &operator=(RFF2 &&) = delete;

        void updateMouseInteraction();

        void update();


        static Settings genDefaultSettings();

        [[nodiscard]] complex<dex> offsetConversion(double logZoom, float clarityMultiplier, int px, int py) const;

        [[nodiscard]] std::array<int, 2> iterationBufferConversion(double logZoom, float clarityMultiplier,
                                                                   const complex<dex> &offset) const;

        [[nodiscard]] dex calcDcMax(const double logZoom, const float clarityMultiplier) const {
            return offsetConversion(logZoom, clarityMultiplier, 0, 0).norm();
        }

        void moveCursor(int px, int py) const;

        [[nodiscard]] uint16_t calcIterationBufferWidth(const Settings &s) const;

        [[nodiscard]] uint16_t calcIterationBufferHeight(const Settings &s) const;
        [[nodiscard]] uint16_t getIterationBufferWidth() const;
        [[nodiscard]] uint16_t getIterationBufferHeight() const;

        void addListeners() override;

        void zoom(int16_t px, int16_t py, double logIncrement);

        void applyDefaultSettings();

        void applyCreateImage();

        void invokeUpdaters();

        void applyShaderSettings(const Settings &s) const;

        void refreshResizeParams(VkExtent2D swapchainExtent) const;

        /**
         * The compute shader has only log-iterations without HNRE. The iteration is small enough to restore from it, so
         * there is no advantage to use the modular iteration.
         */
        [[nodiscard]] static bool useModularIteration(const Settings &s) {
            return !s.render.computeShader.use || s.fractal.hnre.hnrePeriodRequests.levels() > 0;
        }

        void refreshModularIteration();

        void registerRenderers() override;

        void refreshSharedImgContexts(VkExtent2D extent) override;

        void overwriteMatrixFromMap(const RFFDynamicMapBinary &map) const;

        [[nodiscard]] static std::filesystem::path getBackupPath(const char *ext);

        void saveBackup(const FractalSettings &frt) const;

        static void saveCurrentLocation(const std::filesystem::path &path, const FractalSettings &frt);

        void saveCurrentShader(const std::filesystem::path &path) const;

        void loadShader(const std::filesystem::path &path);

        void loadLocation(const std::filesystem::path &path);

        [[nodiscard]] int16_t getMouseXOnIterationBuffer(int mx) const;

        [[nodiscard]] int16_t getMouseYOnIterationBuffer(int my) const;
        void askBackupLoad();

        void recomputeThreaded(RecomputeMode recomputeMode);

        void moveCursorToCenter() const;

        void beforeIterationFill(const Settings &s, const FractalSettings &requested) const;

        static void matchSettingsBeforeCreatingRenderData(Settings &s);

        void loadSettingsFromRenderData(Settings &s) const;

        /**
         * Whether the reused reference is made for a much deeper zoom than the given settings. The last captured period
         * is not valid there.
         */
        [[nodiscard]] bool isReferenceTooDeep(const Settings &s) const;

        /** Whether the captured rows of the current reference can be repeated. */
        [[nodiscard]] bool isLoopAvailable(const FractalSettings &frt) const;

        /** Changes the zoom of the loop. The reference is generated only if its number type is not available. */
        RFFResult prepareLoop(double startTime, const Settings &s, dex dcMax);

        RFFResult prepareRenderData(double startTime, const Settings &s);



        template<Number Num>
        void fillIterationMultithreaded(MB2Perturbator<Num> &ptb, double startTime, const Settings &s);

        template<Number Num, ComputeShaderHNREMode Mode>
        void fillIterationComputeShader(CPCIterate<Num, Mode> *target, double startTime, const Settings &s);

        /** Releases the memory of the compute shaders, except for the target. */
        void clearOtherComputeShaders(const vkh::ComputePipelineConfigurator *target) const;

        bool fillIteration(double startTime, const Settings &s);

        void afterComputeFinally(bool success);


        void setStatusMessage(const int index, std::string &&message) {
            bottomPanel.setStatusMessage(index, std::move(message));
        }

        void setTooltipMessage(const int index, std::string &&tooltip) {
            bottomPanel.setTooltipMessage(index, std::move(tooltip));
        }


        [[nodiscard]] Settings &getSettings() { return settings; }

        [[nodiscard]] ParallelRenderState &getState() { return state; }

        /** The render thread can replace the data at any time, so it must be kept while it is used. */
        [[nodiscard]] std::shared_ptr<MB2RenderDataBase> getCurrentRenderData() const {
            std::scoped_lock lock(requests.recomputeMutex);
            return renderData;
        }

        [[nodiscard]] CachedMemoryPool &getApproxTableCache() const { return *memoryPool; }

        [[nodiscard]] UpdateRequests &getRequests() { return requests; }


        /** The previous data is destroyed after unlocking, if the other threads are not using it. */
        void setCurrentRenderData(std::shared_ptr<MB2RenderDataBase> data) {
            std::scoped_lock lock(requests.recomputeMutex);
            renderData.swap(data);
        }

        [[nodiscard]] BackgroundThreads &getBackgroundThreads() { return backgroundThreads; }

        [[nodiscard]] RFFDynamicMapBinary generateMap(const MB2RenderDataBase &data) const {
            const auto &buf = *renderer->pixelIterationBuffer;
            const bool raw = buf.isRawIterationValid();
            // the pixels not computed yet are saved as empty
            std::vector<double> logIterations = buf.logBuf().getData();
            std::ranges::replace(logIterations, LOG_ITERATION_NOT_COMPUTED, 0.0);
            return RFFDynamicMapBinary{data.fractalSettings.general.logZoom,
                                       data.getReference()->hnreMergedPeriod(),
                                       data.fractalSettings.perturbation.logMaxIteration,
                                       std::move(logIterations),
                                       buf.getWidth(),
                                       buf.getHeight(),
                                       raw ? buf.getPeriodMat() : HNREPeriodMat(),
                                       raw ? buf.getIterations() : std::vector<itt::ptb>(),
                                       raw ? buf.getDecIterations() : std::vector<double>()};
        }


        [[nodiscard]] vkh::WindowContext &getWindowContext() const { return *rootWindowContext; }

        /** The interval of the current image, 0 if the automatic interval is not used. */
        [[nodiscard]] double getAutoIntervalLength(const ModularChannel channel) const {
            return renderer->descriptorStorage->iteration->getAutoIntervals()[static_cast<size_t>(channel)].length;
        }

        /** The current strength of each layer of the palette, see ShdPaletteSettings::createLayers() */
        [[nodiscard]] const std::vector<float> &getPaletteStrengths() const {
            return renderer->descriptorStorage->iteration->getPaletteStrengths();
        }


        template<typename P>
            requires std::is_base_of_v<Preset, P>
        void applyPreset(P &preset);

        void onStart();

        void initialize();

        void onResize(VkExtent2D newExtent);

        void onQuit();

        void resolveRequests();

        void resolveCreateImageRequest();

        [[nodiscard]] RFFResult createAppropriateRenderData(bool computeShader, double logZoomTest, double startTime,
                                                            const FractalSettings &frt, dex dcMax, int64_t exp10,
                                                            uint64_t refInitialCapacity);

        /** Locates the minibrot using the current reference, it can be regenerated to verify the result. */
        [[nodiscard]] RFFResult locateMinibrot(const Settings &s, double startTime, MB2LocateResult &result);

        [[nodiscard]] VideoKeyframeProgressInfo &getKeyframeProgressInfo() { return videoKeyframeProgressInfo; }

        [[nodiscard]] VideoProgressInfo &getVideoProgressInfo() { return videoProgressInfo; }

        static std::string periodToStatusString(dex period);

        auto getFnFindingMBCenter(double startTime);

        auto getFnCreatingTable(double startTime);

        auto getFnRefCalc(double startTime);

    protected:
        void renderImGui() override;


    private:
        static void initImGui();
    };

    template<Number Num>
    void RFF2::fillIterationMultithreaded(MB2Perturbator<Num> &ptb, const double startTime, const Settings &s) {
        std::atomic renderPixelsCount = 0;
        const uint16_t w = getIterationBufferWidth();
        const uint16_t h = getIterationBufferHeight();

        uint32_t len = static_cast<uint32_t>(w) * h;
        const size_t levels = ptb.hnreFirstReferenceChainIndices.size();


        auto func = [this, &s, &ptb, len, levels, &renderPixelsCount](SIMDChunk &chunk) {
            std::array<complex<Num>, RFF_SIMD_CHUNK_SIZE> dcs;
            std::array<IterationView, RFF_SIMD_CHUNK_SIZE> itViews;
            std::array<double, RFF_SIMD_CHUNK_SIZE> logIterations{};
            const bool useModular = renderer->pixelIterationBuffer->isUsingModular();
            std::vector<itt::ptb> tempIterations(useModular ? 0 : levels); // reused by all pixels in the chunk
            double tempDecIteration = 0;

            for (uint32_t i = 0; i < chunk.validLen; ++i) {
                const uint32_t x = chunk.data[i].x;
                const uint32_t y = chunk.data[i].y;
                dcs[i] = static_cast<complex<Num>>(
                        offsetConversion(s.fractal.general.logZoom, s.render.display.clarityMultiplier, x, y) * ptb.loopScale);
                itViews[i] = renderer->pixelIterationBuffer->makeIterationView(x, y);
                RFF_ASSERT(i < len);
            }

            for (size_t i = 0; i < chunk.validLen; ++i) {
                // log-iteration must be visible after the modular values are generated
                IterationView view = itViews[i];
                view.logIteration = &logIterations[i];
                if (!useModular) {
                    view.iterationsArray = tempIterations;
                    view.decIteration = &tempDecIteration;
                }
                ptb.compute(view, dcs[i]);
            }
            renderer->pixelIterationBuffer->publish(std::span(itViews).first(chunk.validLen),
                                                    std::span(logIterations).first(chunk.validLen));
            renderPixelsCount += chunk.validLen;
        };


        const auto previewer =
                ParallelDispatcher(state, w, h, s.fractal.general.threads,
                                                s.render.display.blockSize, std::move(func),
                                                [this](const uint32_t columns) {
                                                    renderer->pixelIterationBuffer->publishGradient(columns);
                                                });


        auto statusThread = std::jthread([&renderPixelsCount, len, this, startTime](const std::stop_token &stop) {
            static double time = rootWindowContext->getWindow()->getTime();
            while (!stop.stop_requested()) {
                const double elapsed = rootWindowContext->getWindow()->getTime() - time;
                if (elapsed > Constants::Status::UI_REFRESH_INTERVAL) {
                    time = rootWindowContext->getWindow()->getTime();
                    float ratio = static_cast<float>(renderPixelsCount.load()) / static_cast<float>(len) * 100;
                    setStatusMessage(Constants::Status::TIME_STATUS,
                                     std::format("Time : {}", Utilities::formatTime(time - startTime)));
                    setStatusMessage(Constants::Status::RENDER_STATUS, std::format("Calculation : {:.3f}%", ratio));
                }
            }
        });


        recomputeFirstRefresh = true;
        updateFractalFrame = true;

        previewer.dispatch();

        statusThread.request_stop();
        statusThread.join();
    }

    template<Number Num, ComputeShaderHNREMode Mode>
    void RFF2::fillIterationComputeShader(CPCIterate<Num, Mode> *target, const double startTime, const Settings &s) {
        setStatusMessage(Constants::Status::RENDER_STATUS, "Preparing Render Meta...");

        const uint32_t width = getIterationBufferWidth();
        const uint32_t height = getIterationBufferHeight();
        const VkExtent2D extent{.width = width, .height = height};

        vkh::CommandPool &commandPool = *computeShaderManager->commandPool;

        renderer->descriptorStorage->renderMetaIteration->resetIterationBuffer(commandPool, width, height);
        clearOtherComputeShaders(target);
        target->resizeWriteBuffer(commandPool, width, height);
        const auto &data = dynamic_cast<const MB2RenderData<Num> &>(*renderData);

        target->setMPAIgnore(s.render.computeShader.completelyIgnoreMpa);
        target->setBatchSize(Constants::Render::COMPUTE_SHADER_INIT_BATCH_SIZE);
        target->clearWriteBuffer(commandPool);
        target->setMeta(s.fractal, s.render, *data.reference, static_cast<complex<Num>>(data.perturbator->off),
                        static_cast<double>(s.fractal.perturbation.logMaxIteration), memoryPool->mpaTable,
                        memoryPool->flattenIndexMapper, commandPool);

        // the iterations of each level, and the decimal part
        const size_t pixels = static_cast<size_t>(width) * height;
        const size_t levels = data.perturbator->hnreFirstReferenceChainIndices.size();
        const VkDeviceSize rawIterationSize = pixels * (levels + 1) * sizeof(itt::ptb);
        const VkDeviceSize maxSize = rootWindowContext->core.getPhysicalDeviceLoader()
                                             .getPhysicalDeviceProperties()
                                             .limits.maxStorageBufferRange;
        // if it is not used, the modular values are restored from the log-iteration
        const bool useRawIteration =
                levels > 1 && renderer->pixelIterationBuffer->isUsingModular() && rawIterationSize <= maxSize;
        computeShaderManager->resetRawIterationBuffer(useRawIteration ? rawIterationSize : 0);
        if constexpr (Mode != ComputeShaderHNREMode::NONE)
            target->setHNREMeta(s.fractal, s.render, *data.perturbator, computeShaderManager->rawIterationBuffer,
                                commandPool);

        // preparing render meta scope


        if (state.interruptRequested()) {
            return;
        }

        const vkh::BufferContext &iterResultCtx =
                renderer->descriptorStorage->renderMetaIteration->getResultIterationBuffer();
        const vkh::BufferContext &batchResultCtx = renderer->descriptorStorage->batchResult->getBatchResultBuffer();
        computeShaderManager->tryCreateOrResizeTransferDstBuffer(batchResultCtx, iterResultCtx, extent);

        const vkh::BufferContext &dstBatchBuffer = computeShaderManager->dstBatchBuffer;
        const vkh::BufferContext &dstIterBuffer = computeShaderManager->dstIterBuffer;


        std::vector<uint32_t> stagingData(width * height);
        uint32_t glitches = width * height;
        uint64_t currentBatchIteration = 0;
        uint32_t batchSizeMultiplier = 1;
        bool prevIgnoreMpa = s.render.computeShader.completelyIgnoreMpa;

        for (uint32_t i = 0; glitches > s.render.computeShader.allowedGlitchPixelCount; ++i) {

            if (state.interruptRequested()) {
                break;
            }


            computeShaderManager->fence->waitAndReset();

            const auto actualTime = std::chrono::high_resolution_clock::now();

            {
                const vkh::CommandBuffer &commandBuffer = *computeShaderManager->commandBuffer;
                const vkh::Fence &fence = *computeShaderManager->fence;
                const VkCommandBuffer cbh = commandBuffer.getCommandBufferHandle();

                const vkh::ScopedCommandBufferExecutor executor(*rootWindowContext, commandBuffer, fence,
                                                                VK_NULL_HANDLE, VK_NULL_HANDLE);


                target->cmdRender(cbh, 0, {});


                if (s.render.computeShader.interpolateIsolated) {
                    {
                        vkh::ScopedPipelineBarrierRecorder spr(cbh);
                        spr.cmdBufferMemoryBarrier(
                                VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT,
                                iterResultCtx.buffer, 0, iterResultCtx.bufferSize, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
                        spr.cmdBufferMemoryBarrier(
                                VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT,
                                batchResultCtx.buffer, 0, batchResultCtx.bufferSize,
                                VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
                    }

                    renderer->computeIgnoreIsolated->cmdRender(cbh, 0, {});
                }
                {
                    vkh::ScopedPipelineBarrierRecorder spr(cbh);
                    spr.cmdBufferMemoryBarrier(VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT,
                                               VK_ACCESS_TRANSFER_READ_BIT, iterResultCtx.buffer, 0,
                                               iterResultCtx.bufferSize, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                               VK_PIPELINE_STAGE_TRANSFER_BIT);

                    spr.cmdBufferMemoryBarrier(VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT,
                                               VK_ACCESS_TRANSFER_READ_BIT, batchResultCtx.buffer, 0,
                                               batchResultCtx.bufferSize, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                               VK_PIPELINE_STAGE_TRANSFER_BIT);
                }
                vkh::BufferImageContextUtils::cmdCopyBuffer(commandBuffer, iterResultCtx, dstIterBuffer);
                vkh::BufferImageContextUtils::cmdCopyBuffer(commandBuffer, batchResultCtx, dstBatchBuffer);
            }

            computeShaderManager->fence->wait();
            const auto elapsed = std::chrono::duration_cast<std::chrono::duration<float>>(
                    std::chrono::high_resolution_clock::now() - actualTime);

            const double time = rootWindowContext->getWindow()->getTime();
            setStatusMessage(Constants::Status::TIME_STATUS,
                             std::format("Time : {}", Utilities::formatTime(time - startTime)));
            setStatusMessage(Constants::Status::RENDER_STATUS,
                             std::format("Batching... ({:L}, {:L}, {:L}ms)", currentBatchIteration, glitches,
                                         static_cast<uint32_t>(elapsed.count() * 1000)));


            currentBatchIteration += Constants::Render::COMPUTE_SHADER_INIT_BATCH_SIZE * batchSizeMultiplier;

            if (elapsed.count() < settings.render.computeShader.preferredBatchDuration) {
                batchSizeMultiplier *= 2;
                target->setBatchSize(Constants::Render::COMPUTE_SHADER_INIT_BATCH_SIZE * batchSizeMultiplier);
            }
            if (elapsed.count() > settings.render.computeShader.preferredBatchDuration * 2) {
                batchSizeMultiplier = std::max(static_cast<uint32_t>(1), batchSizeMultiplier / 2);
                target->setBatchSize(Constants::Render::COMPUTE_SHADER_INIT_BATCH_SIZE * batchSizeMultiplier);
            }
            bool currIgnoreMpa = settings.render.computeShader.completelyIgnoreMpa ||
                                 (i > settings.render.computeShader.automaticAcceptMpaBatches &&
                                  settings.render.computeShader.automaticAcceptMpaBatches != 0);
            if (prevIgnoreMpa != currIgnoreMpa) {
                batchSizeMultiplier = 1;
                target->setMPAIgnore(currIgnoreMpa);
                target->setBatchSize(Constants::Render::COMPUTE_SHADER_INIT_BATCH_SIZE);
                prevIgnoreMpa = currIgnoreMpa;
            }


            memcpy(stagingData.data(), dstBatchBuffer.mappedMemory, dstBatchBuffer.bufferSize);
            renderer->pixelIterationBuffer->overwriteLogIterations(dstIterBuffer.mappedMemory,
                                                                   dstIterBuffer.bufferSize);

            glitches = std::ranges::count_if(stagingData, [](const uint32_t data) {
                return static_cast<ComputeShaderPixelResult>(data) == ComputeShaderPixelResult::RUNNING;
            });

            updateFractalFrame = true;
        } // batching and checking scope

        // the keyframe marked as completed is saved without the remaining pixels, so the iterations are still required
        if (!useRawIteration ||
            (state.interruptRequested() && !videoKeyframeProgressInfo.setCurrentframeAsCompleted))
            return;

        computeShaderManager->readRawIterationBuffer([&](const std::byte *raw) {
            const auto *iterations = reinterpret_cast<const itt::ptb *>(raw);
            const auto *decIterations = reinterpret_cast<const double *>(iterations + pixels * levels);
            renderer->pixelIterationBuffer->overwriteRawIterations(
                    {iterations, pixels * levels}, {decIterations, pixels}, stagingData);
        });
        updateFractalFrame = true;
    }


    template<typename P>
        requires std::is_base_of_v<Preset, P>
    void RFF2::applyPreset(P &preset) {
        if constexpr (std::is_base_of_v<Presets::CalculationPreset, P>) {
            if constexpr (std::is_base_of_v<Presets::CalculationPresets::ApproxPreset, P>) {
                settings.fractal.mpa = preset.genMPA();
                requests.requestRecompute();
            }
            if constexpr (std::is_base_of_v<Presets::CalculationPresets::CompressPreset, P>) {
                settings.fractal.reference.compression = preset.genRefComp();
                requests.requestRecompute();
            }
            if constexpr (std::is_base_of_v<Presets::CalculationPresets::ReferenceSyncPreset, P>) {
                settings.fractal.reference.sync = preset.genRefSync();
                requests.requestRecompute();
            }
        }
        if constexpr (std::is_base_of_v<Presets::RenderPreset, P>) {
            if constexpr (std::is_base_of_v<Presets::RenderPresets::DisplayPreset, P>) {
                settings.render.display = preset.genDisplay();
                requests.requestResize(rootWindowContext->getSwapchain().getSwapchainExtent());
                requests.requestRecompute();
            }
            if constexpr (std::is_base_of_v<Presets::RenderPresets::ComputeShaderPreset, P>) {
                settings.render.computeShader = preset.genComputeShader();
            }
        }
        if constexpr (std::is_base_of_v<Presets::ResolutionPreset, P>) {
            auto r = preset.genResolution();
            rootWindowContext->getWindow()->setResolution(r[0], r[1]);
        }
        if constexpr (std::is_base_of_v<Presets::ShaderPreset, P>) {
            if constexpr (std::is_base_of_v<Presets::ShaderPresets::PalettePreset, P>) {
                ShdPaletteSettings palette = preset.genPalette();
                // the preset does not determine them, except for the palette which has specific periods
                palette.autoInterval = settings.shader.palette.autoInterval;
                if (preset.isIntervalFixed())
                    palette.autoInterval.use = false;
                // the higher levels are not visible if it is too small, so the preset determines it
                if (palette.levels.size() == 1 && palette.levels.front().powerCount == 0)
                    palette.autoIntervalCycles = settings.shader.palette.autoIntervalCycles;
                palette.equalize = settings.shader.palette.equalize;
                palette.trimRatio = settings.shader.palette.trimRatio;
                settings.shader.palette = std::move(palette);
            }
            if constexpr (std::is_base_of_v<Presets::ShaderPresets::StripePreset, P>) {
                ShdStripeSettings stripe = preset.genStripe();
                stripe.autoInterval = settings.shader.stripe.autoInterval;
                stripe.firstIntervalCycles = settings.shader.stripe.firstIntervalCycles;
                stripe.secondIntervalCycles = settings.shader.stripe.secondIntervalCycles;
                settings.shader.stripe = stripe;
            }
            if constexpr (std::is_base_of_v<Presets::ShaderPresets::SurfacePreset, P>) {
                ShdSurfaceSettings surface = preset.genSurface();
                surface.autoInterval = settings.shader.surface.autoInterval;
                settings.shader.surface = surface;
            }
            if constexpr (std::is_base_of_v<Presets::ShaderPresets::EdgeGlowPreset, P>) {
                ShdEdgeGlowSettings edgeGlow = preset.genEdgeGlow();
                edgeGlow.autoInterval = settings.shader.edgeGlow.autoInterval;
                settings.shader.edgeGlow = edgeGlow;
            }
            if constexpr (std::is_base_of_v<Presets::ShaderPresets::ColorPreset, P>) {
                settings.shader.color = preset.genColor();
            }
            if constexpr (std::is_base_of_v<Presets::ShaderPresets::FogPreset, P>) {
                settings.shader.fog = preset.genFog();
            }
            if constexpr (std::is_base_of_v<Presets::ShaderPresets::BloomPreset, P>) {
                settings.shader.bloom = preset.genBloom();
            }
            if constexpr (std::is_base_of_v<Presets::ShaderPresets::LightRaysPreset, P>) {
                settings.shader.lightRays = preset.genLightRays();
            }
            if constexpr (std::is_base_of_v<Presets::ShaderPresets::ToneMappingPreset, P>) {
                settings.shader.toneMapping = preset.genToneMapping();
            }
            requests.requestShader();
        }
    }
    inline auto RFF2::getFnFindingMBCenter(double startTime) {
        return [this, startTime](const float i) {
            static double time = rootWindowContext->getWindow()->getTime();
            const double elapsed = rootWindowContext->getWindow()->getTime() - time;
            if (elapsed > Constants::Status::UI_REFRESH_INTERVAL) {
                time = rootWindowContext->getWindow()->getTime();
                setStatusMessage(Constants::Status::RENDER_STATUS, std::format("Locating : {:.3f}%", i * 100));
                setStatusMessage(Constants::Status::TIME_STATUS,
                                 std::format("Time : {}", Utilities::formatTime(time - startTime)));
            }
        };
    }

    inline auto RFF2::getFnCreatingTable(double startTime) {
        return [this, startTime](const float i) {
            static double time = rootWindowContext->getWindow()->getTime();
            const double elapsed = rootWindowContext->getWindow()->getTime() - time;
            if (elapsed > Constants::Status::UI_REFRESH_INTERVAL) {
                time = rootWindowContext->getWindow()->getTime();
                setStatusMessage(Constants::Status::RENDER_STATUS, std::format("MP-Approximation : {:.3f}%", i * 100));

                setStatusMessage(Constants::Status::TIME_STATUS,
                                 std::format("Time : {}", Utilities::formatTime(time - startTime)));
            }
        };
    }
    inline auto RFF2::getFnRefCalc(double startTime) {
        return [this, startTime](const dex p) {
            static double time = rootWindowContext->getWindow()->getTime();
            const double elapsed = rootWindowContext->getWindow()->getTime() - time;
            if (elapsed > Constants::Status::UI_REFRESH_INTERVAL) {
                time = rootWindowContext->getWindow()->getTime();
                setStatusMessage(Constants::Status::RENDER_STATUS, periodToStatusString(p));
                setStatusMessage(Constants::Status::TIME_STATUS,
                                 std::format("Time : {}", Utilities::formatTime(time - startTime)));
            }
        };
    }
} // namespace merutilm::rff2
