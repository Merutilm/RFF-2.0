//
// Created by Merutilm on 2025-08-08.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#include "RFF2.hpp"

#include <ranges>

#include "../algorithm/MB2Locator.hpp"
#include "../io/RFFLocationBinary.hpp"
#include "../io/RFFShaderBinary.hpp"
#include "../preset/calc/approx/ClcApproxPresets.hpp"
#include "../preset/calc/compress/ClcCompressPresets.hpp"
#include "../preset/calc/sync/ClcSyncPresets.hpp"
#include "../preset/render/compute/RndComputePresets.hpp"
#include "../preset/render/display/RndDisplayPresets.hpp"
#include "../preset/shader/bloom/ShdBloomPresets.hpp"
#include "../preset/shader/color/ShdColorPresets.hpp"
#include "../preset/shader/fog/ShdFogPresets.hpp"
#include "../preset/shader/palette/ShdLegacyPalettePresets.hpp"
#include "../preset/shader/stripe/ShdStripePresets.hpp"
#include "../preset/shader/surface/ShdSurfacePresets.hpp"
#include "../util/ImGuiUtils.hpp"
#include "../util/Utilities.h"
#include "../vulkan/GPCDownsampleForBlur.hpp"
#include "../vulkan/SharedImageContextIndices.hpp"
#include "../vulkan/desc/SharedDescriptorTemplate.hpp"
#include "FnExplore.hpp"
#include "FnFile.hpp"
#include "FnFractal.hpp"
#include "FnPreset.hpp"
#include "FnRender.hpp"
#include "FnShader.hpp"
#include "FnVideo.hpp"
#include "IOUtilities.h"
#include "imgui.h"
#include "nfd.hpp"
#include "opencv2/opencv.hpp"
#include "vulkan-helper/engine/executor/ScopedNewCommandBufferExecutor.hpp"
#include "vulkan-helper/engine/window/PlatformWindow.hpp"
#include "vulkan-helper/util/BarrierUtils.hpp"
#include "vulkan-helper/util/BufferImageContextUtils.hpp"


namespace merutilm::rff2 {


    void RFF2::onStart() {
        initialize();
        applyShaderSettings(settings);
        refreshResizeParams(rootWindowContext->getSwapchain().getSwapchainExtent());
        askBackupLoad();
        requests.requestRecompute();
    }

    void RFF2::initialize() {
        cursorManager = std::make_unique<CursorManager>(rootWindowContext->getWindow()->getWindow());
        computeShaderManager = std::make_unique<ComputeShaderRenderManager>(*rootWindowContext);
        memoryPool = std::make_unique<CachedMemoryPool>(*rootWindowContext);
        NFD::Init();
        initImGui();
    }

    void RFF2::onResize(const VkExtent2D newExtent) {
        recreateContexts(newExtent);
        if (newExtent.width > 0 || newExtent.height > 0) {
            engine->getCore().getLogicalDevice().waitDeviceIdle();
            state.cancel();
            refreshResizeParams(newExtent);
            requests.requestRecompute();
            backgroundThreads.notifyAll();
        }
    }


    void RFF2::onQuit() {
        state.cancel();
        renderer = nullptr;
        NFD::Quit();
    }


    void RFF2::resolveRequests() {

        if (requests.defaultSettingsRequested) {
            applyDefaultSettings();
            requests.defaultSettingsRequested.exchange(false);
            backgroundThreads.notifyAll();
        }

        if (requests.shaderRequested) {
            applyShaderSettings(settings);
            requests.shaderRequested.exchange(false);
            backgroundThreads.notifyAll();
        }

        {
            std::scoped_lock lock2(requests.resizeMutex);
            if (requests.resizeRequested.exchange(false)) {
                onResize(requests.resizeRequestedExtent);
                backgroundThreads.notifyAll();
            }
        }
        if (requests.recomputeRequestedState == ComputeState::REQUESTED) {
            // the previous thread must be finished before the state is changed to RUNNING,
            // otherwise it overwrites the state of the next one to CANCELLED.
            state.cancel();

            RecomputeMode recomputeMode;
            {
                std::scoped_lock lock2(requests.recomputeMutex);
                requests.recomputeRequestedState = ComputeState::RUNNING;
                recomputeMode = requests.recomputeMode;
            }
            refreshModularIteration();
            recomputeThreaded(recomputeMode);
            // it is threaded, do not notify
        }
    }

    void RFF2::resolveCreateImageRequest() {
        std::scoped_lock lock(requests.createImageMutex);
        if (requests.createImageRequested.exchange(false)) {
            applyCreateImage();
            backgroundThreads.notifyAll();
        }
    }

    RFFResult RFF2::createAppropriateRenderData(const bool computeShader, const double logZoomTest,
                                                const double startTime, const FractalSettings &frt, const dex dcMax,
                                                const int64_t exp10, const size_t refInitialCapacity) {
        const auto fnPublish = [this](std::shared_ptr<MB2RenderDataBase> data) {
            setCurrentRenderData(std::move(data));
        };
        if (computeShader) {
            if (logZoomTest <= Constants::Fractal::COMPUTESHADER_ZOOM_THRESHOLD) {
                const RFFResult r = FloatMB2RenderData::createRenderData(
                        state, frt, computeShader, *memoryPool, dcMax, exp10, refInitialCapacity,
                        getFnRefCalc(startTime), getFnCreatingTable(startTime), fnPublish);
                // the transform between the levels of HNRE can be larger than the zoom
                if (r != RFFResults::SUCCESS || renderData->getReference()->hnreMaxLogTransform() <=
                                                        Constants::Fractal::COMPUTESHADER_ZOOM_THRESHOLD)
                    return r;
            }
            return FexMB2RenderData::createRenderData(state, frt, computeShader, *memoryPool, dcMax, exp10,
                                                      refInitialCapacity, getFnRefCalc(startTime),
                                                      getFnCreatingTable(startTime), fnPublish);
        } else {
            if (logZoomTest > Constants::Fractal::MULTITHREAD_ZOOM_THRESHOLD) {
                return DexMB2RenderData::createRenderData(state, frt, computeShader, *memoryPool, dcMax, exp10,
                                                          refInitialCapacity, getFnRefCalc(startTime),
                                                          getFnCreatingTable(startTime), fnPublish);
            } else {
                return DoubleMB2RenderData::createRenderData(state, frt, computeShader, *memoryPool, dcMax, exp10,
                                                             refInitialCapacity, getFnRefCalc(startTime),
                                                             getFnCreatingTable(startTime), fnPublish);
            }
        }
    }


    RFFResult RFF2::locateMinibrot(const Settings &s, const double startTime, MB2LocateResult &result) {
        if (!renderData)
            return RFFResults::ERROR_NULL;

        const auto generateReference = [this, &s, startTime](const FractalSettings &frt) {
            const double logZoom = frt.general.logZoom;
            return createAppropriateRenderData(s.render.computeShader.use, logZoom, startTime, frt,
                                               calcDcMax(logZoom, s.render.display.clarityMultiplier),
                                               Perturbator::getExp10WithSettings(frt.reference, logZoom),
                                               renderData->getReference()->calcTotalLength());
        };

        Settings matched = s;
        matchSettingsBeforeCreatingRenderData(matched);
        FractalSettings &frt = matched.fractal;
        for (uint32_t i = 0; i < Constants::Fractal::HNRE_MAX_LOCATE_ATTEMPTS; ++i) {
            if (i > 0) {
                // The orbit was changed at the result, so its reference has no periodic point to locate.
                // The minibrot is found again near the result, by using the original zoom level.
                frt.general.logZoom = s.fractal.general.logZoom;
                if (const RFFResult r = generateReference(frt); r != RFFResults::SUCCESS) {
                    requests.requestRecompute(); // the current reference is not for the current location
                    return r;
                }
            }
            if (const RFFResult r = MB2Locator(state, *renderData, s.explore.locator, getFnFindingMBCenter(startTime))
                                            .locate(result);
                r != RFFResults::SUCCESS) {
                if (i > 0)
                    requests.requestRecompute();
                return r;
            }
            // the orbit is always the same if the level never goes down
            if (renderData->getReference()->chainCount() == renderData->getReference()->hnreCount())
                return RFFResults::SUCCESS;

            frt.reference.center = result.center;
            frt.general.logZoom = result.logZoom;
            if (const RFFResult r = generateReference(frt); r != RFFResults::SUCCESS) {
                requests.requestRecompute();
                return r;
            }

            // the result is valid if the minibrot is visible
            const int64_t exp10 = Perturbator::getExp10WithSettings(frt.reference, result.logZoom);
            const auto nucleusOff =
                    static_cast<complex<dex>>(renderData->getReference()->hnreApproximateNucleusOffset(exp10));
            if (nucleusOff.norm() < calcDcMax(result.logZoom, s.render.display.clarityMultiplier))
                return RFFResults::SUCCESS;
        }
        requests.requestRecompute();
        return RFFResults::ERROR_LOCATOR_NUCLEUS_OUT_OF_SCREEN;
    }

    void RFF2::updateMouseInteraction() {
        double mdx;
        double mdy;
        glfwGetCursorPos(rootWindowContext->getWindow()->getWindow(), &mdx, &mdy);
        const auto mx = static_cast<int>(mdx);
        const auto my = static_cast<int>(mdy);
        const uint16_t x = getMouseXOnIterationBuffer(mx);
        const uint16_t y = getMouseYOnIterationBuffer(my);
        if (renderer->pixelIterationBuffer == nullptr || x >= getIterationBufferWidth() ||
            y >= getIterationBufferHeight()) {
            return;
        }
        const auto it = renderer->pixelIterationBuffer->logBuf()(x, y);
        setStatusMessage(Constants::Status::ITERATION_STATUS,
                         it == LOG_ITERATION_NOT_COMPUTED
                                 ? "Iterations : -"
                                 : std::format("Iterations : {}", Utilities::numToString(rff_math::exp10(it))));
    }

    void RFF2::update() {
        updateMouseInteraction();
        resolveRequests();

        // The image is the last frame, so all pixels calculated before the request must be rendered first.
        const bool createImage = requests.createImageRequested;
        invokeUpdaters();
        renderer->render();

        if (createImage)
            resolveCreateImageRequest();
    }


    Settings RFF2::genDefaultSettings() {
#ifndef NDEBUG
        return Settings{.file = {.autoSaveBackup = true},
                        .fractal =
                                FractalSettings{.general = {.bailout = 2.1f, .logZoom = 2, .threads = 1},
                                                .reference =
                                                        {
                                                                .center = fixed_point_complex(
                                                                        "-0.85", "0", Perturbator::logZoomToExp10(2)),
                                                                .useParallelRefCalculation = false,
                                                                .sync = ClcSyncPresets::Fast().genRefSync(),
                                                                .compression = {.minCompressSize = 0,
                                                                                .compressionThresholdPower = 0},
                                                                .reuse = false,
                                                                .useFixedPrecision = false,
                                                                .partitionSize = 512,
                                                                .fixedPrecisionNeg = 1,
                                                        },
                                                .mpa = ClcApproxPresets::UltraFast().genMPA(),
                                                .perturbation = {.logMaxIteration = 3,
                                                                 .smoothIteration = true,
                                                                 .modularIteration = true,
                                                                 .autoMaxIteration = true,
                                                                 .interiorDetectRadiusPower = 9,
                                                                 .autoIterationMultiplier = 100,
                                                                 .absoluteIterationMode = false},
                                                .hnre = {.hnrePeriodRequests = {},
                                                         .hnreRadiusThresholdPower = 0,
                                                         .hnreMaxIterationMultiplier = 100,
                                                         .hnreInterferenceTolerancePower =
                                                                 Constants::Fractal::HNRE_INTERFERENCE_TOLERANCE_POWER}},
                        .render = {.display = RndDisplayPresets::Low().genDisplay(),
                                   .computeShader = RndComputePresets::None().genComputeShader()},
                        .shader = {.palette =
                                           ShdLegacyPalettePresets(ShdLegacyPalettePresets::Type::LONG_STRATA).genPalette(),
                                   .stripe = ShdStripePresets::Disabled().genStripe(),
                                   .surface = ShdSurfacePresets::Disabled().genSurface(),
                                   .color = ShdColorPresets::Disabled().genColor(),
                                   .fog = ShdFogPresets::Disabled().genFog(),
                                   .bloom = ShdBloomPresets::Disabled().genBloom(),
                                   .noiseReduction = {true, 2, 0.1f},
                                   .fractal3D = {false, 85, 0, 1, 0, 10.f}},
                        .video = {.data = {.defaultZoomIncrement = 2, .isStatic = false},
                                  .animation = {.overZoom = 2, .showText = true, .mps = 1},
                                  .exportation = {.fps = 60, .quality = 23}},
                        .explore = {.autoMoveCursorToCenter = false, .locator = {.burst = false}}};
#else
        return Settings{
                .file = {.autoSaveBackup = true},
                .fractal = FractalSettings{.general = {.bailout = 2.1f,
                                                       .logZoom = 2,
                                                       .threads = std::thread::hardware_concurrency() - 1},
                                           .reference =
                                                   {
                                                           .center = fixed_point_complex(
                                                                   "-0.85", "0", Perturbator::logZoomToExp10(2)),
                                                           .useParallelRefCalculation = false,
                                                           .sync = ClcSyncPresets::Fast().genRefSync(),
                                                           .compression = ClcCompressPresets::None().genRefComp(),
                                                           .reuse = false,
                                                           .useFixedPrecision = false,
                                                           .partitionSize = 512,
                                                           .fixedPrecisionNeg = 1,
                                                   },
                                           .mpa = ClcApproxPresets::UltraFast().genMPA(),
                                           .perturbation = {.logMaxIteration = 3,
                                                            .smoothIteration = true,
                                                            .modularIteration = true,
                                                            .autoMaxIteration = true,
                                                            .interiorDetectRadiusPower = 9,
                                                            .autoIterationMultiplier = 100,
                                                            .absoluteIterationMode = false},
                                           .hnre = {.hnrePeriodRequests = {},
                                                    .hnreRadiusThresholdPower = 0,
                                                    .hnreMaxIterationMultiplier = 100,
                                                    .hnreInterferenceTolerancePower =
                                                            Constants::Fractal::HNRE_INTERFERENCE_TOLERANCE_POWER}},
                .render = {.display = RndDisplayPresets::High().genDisplay(),
                           .computeShader = RndComputePresets::None().genComputeShader()},
                .shader = {.palette =
                                   ShdLegacyPalettePresets(ShdLegacyPalettePresets::Type::LONG_STRATA).genPalette(),
                           .stripe = ShdStripePresets::Disabled().genStripe(),
                           .surface = ShdSurfacePresets::Disabled().genSurface(),
                           .color = ShdColorPresets::Disabled().genColor(),
                           .fog = ShdFogPresets::Disabled().genFog(),
                           .bloom = ShdBloomPresets::Disabled().genBloom(),
                           .noiseReduction = {.use = true, .similarCountThreshold = 2, .differenceThreshold = 0.1f},
                           .fractal3D = {.use = false,
                                         .altitude = 85,
                                         .rotation = 0,
                                         .distance = 1,
                                         .baseIteration = 0,
                                         .depthDivisor = 10.f}

                },
                .video = {.data = {.defaultZoomIncrement = 2, .isStatic = false},
                          .animation = {.overZoom = 2, .showText = true, .mps = 1},
                          .exportation = {.fps = 60, .quality = 23}},
                .explore = {.autoMoveCursorToCenter = false, .locator = {.burst = false}}};
#endif
    }

    complex<dex> RFF2::offsetConversion(const double logZoom, const float clarityMultiplier, const int px,
                                        const int py) const {
        const double bufOffX = static_cast<double>(px) - static_cast<double>(getIterationBufferWidth()) / 2.0;
        const double bufOffY = static_cast<double>(py) - static_cast<double>(getIterationBufferHeight()) / 2.0;
        return complex{.re = dex(bufOffX), .im = dex(bufOffY)} / rff_math::exp10(logZoom) / dex(clarityMultiplier);
    }

    std::array<int, 2> RFF2::iterationBufferConversion(const double logZoom, const float clarityMultiplier,
                                                       const complex<dex> &offset) const {
        const auto [re, im] = static_cast<complex<double>>(offset * dex(clarityMultiplier) * rff_math::exp10(logZoom));

        const auto px = static_cast<int>((re < 0 ? std::round(re) : std::ceil(re)) + getIterationBufferWidth() / 2.0);
        const auto py = static_cast<int>((im < 0 ? std::round(im) : std::ceil(im)) + getIterationBufferHeight() / 2.0);
        return {px, py};
    }

    void RFF2::moveCursor(const int px, const int py) const {
        const auto mx = static_cast<int>(static_cast<float>(px) / settings.render.display.clarityMultiplier);
        const auto my = static_cast<int>(static_cast<float>(py) / settings.render.display.clarityMultiplier);
        glfwSetCursorPos(rootWindowContext->getWindow()->getWindow(), mx,
                         rootWindowContext->getSwapchain().getSwapchainExtent().height - my);
    }

    uint16_t RFF2::calcIterationBufferWidth(const Settings &s) const {
        const float multiplier = s.render.display.clarityMultiplier;
        return static_cast<uint16_t>(static_cast<float>(rootWindowContext->getSwapchain().getSwapchainExtent().width) *
                                     multiplier);
    }

    uint16_t RFF2::calcIterationBufferHeight(const Settings &s) const {
        const float multiplier = s.render.display.clarityMultiplier;
        return static_cast<uint16_t>(static_cast<float>(rootWindowContext->getSwapchain().getSwapchainExtent().height) *
                                     multiplier);
    }

    uint16_t RFF2::getIterationBufferWidth() const { return renderer->pixelIterationBuffer->getWidth(); }

    uint16_t RFF2::getIterationBufferHeight() const { return renderer->pixelIterationBuffer->getHeight(); }


    void RFF2::addListeners() {
        auto &eventSystem = rootWindowContext->getWindow()->eventSystem;

        eventSystem.applicationLifecycle.onUpdate.add([this] { update(); });

        eventSystem.resize.onResize.add([this](const int w, const int h) {
            const auto extent = VkExtent2D{.width = static_cast<uint32_t>(w), .height = static_cast<uint32_t>(h)};
            requests.requestResize(extent);
        });

        eventSystem.applicationLifecycle.onStart.add([this] { onStart(); });

        eventSystem.applicationLifecycle.onQuit.add([this] {
            rootWindowContext->core.getLogicalDevice().waitDeviceIdle();
            onQuit();
        });


        eventSystem.mouse.onMouseEnter.add(
                [this] { glfwSetCursor(cursorManager->window, cursorManager->crosshairCursor); });
        eventSystem.mouse.onMouseExit.add([this] { glfwSetCursor(cursorManager->window, nullptr); });

        eventSystem.mouseDrag.onMouseDrag.add(
                [this](const int mb, const int mx, const int my, const int mdx, const int mdy) {
                    if (settings.fractal.hnre.lockLocationForHNRELoop)
                        return;

                    const int16_t x = getMouseXOnIterationBuffer(mx);
                    const int16_t y = getMouseYOnIterationBuffer(my);
                    const auto dx = static_cast<int16_t>(getMouseXOnIterationBuffer(mx - mdx) - x);
                    const auto dy = static_cast<int16_t>(getMouseYOnIterationBuffer(my - mdy) - y);
                    const auto dxr = -static_cast<float>(dx) / static_cast<float>(getIterationBufferWidth());
                    const auto dyr = static_cast<float>(dy) / static_cast<float>(getIterationBufferHeight());
                    const auto dz = pow(10.0f, -zoomAnimationInfo.targetLogZoomOffsetAim);

                    updateFractalFrame = false;
                    zoomAnimationInfo.startDrag(glm::vec2{dxr * dz, dyr * dz});

                    if (mb == GLFW_MOUSE_BUTTON_LEFT) {
                        const float m = settings.render.display.clarityMultiplier;
                        const double logZoom = settings.fractal.general.logZoom;
                        const int64_t exp10 = Perturbator::getExp10WithSettings(settings.fractal.reference, logZoom);

                        fixed_point_complex &center = settings.fractal.reference.center;
                        center.set_exp10(exp10);
                        dex zoom = rff_math::exp10(logZoom);
                        const fixed_point_complex add(dex(static_cast<double>(dx) / m) / zoom,
                                                      dex(static_cast<double>(dy) / m) / zoom, exp10);
                        fixed_point_complex::add(center, center, add);
                    }
                });
        eventSystem.mouseDrag.onMouseDragEnd.add([this](const int mb, const int, const int) {
            if (mb == GLFW_MOUSE_BUTTON_LEFT && !settings.fractal.hnre.lockLocationForHNRELoop) {
                updateFractalFrame = false;
                zoomAnimationInfo.endDrag();
                requests.requestRecompute();
            }
        });
        eventSystem.mouseWheel.onMouseScroll.add([this](const int value) {
            settings.fractal.general.logZoom = std::max(Constants::Fractal::ZOOM_MIN, settings.fractal.general.logZoom);
            double mdx;
            double mdy;
            glfwGetCursorPos(rootWindowContext->getWindow()->getWindow(), &mdx, &mdy);
            const auto mx = static_cast<int>(mdx);
            const auto my = static_cast<int>(mdy);
            const int16_t mix = getMouseXOnIterationBuffer(mx);
            const int16_t miy = getMouseYOnIterationBuffer(my);
            zoom(mix, miy, value > 0 ? Constants::Fractal::ZOOM_INTERVAL : -Constants::Fractal::ZOOM_INTERVAL);
        });
    }


    void RFF2::zoom(const int16_t px, const int16_t py, const double logIncrement) {

        settings.fractal.general.logZoom = std::max(Constants::Fractal::ZOOM_MIN, settings.fractal.general.logZoom);
        if (settings.fractal.hnre.lockLocationForHNRELoop) {
            // the center is fixed
            settings.fractal.general.logZoom += logIncrement;
            zoomAnimationInfo.changeZoomAim(logIncrement, glm::vec2{0, 0});
            requests.requestRecompute();
            return;
        }

        const int16_t mix = px;
        const int16_t miy = py;
        const auto mxr = static_cast<float>(mix) / static_cast<float>(getIterationBufferWidth()) - 0.5f;
        const auto myr = static_cast<float>(miy) / static_cast<float>(getIterationBufferHeight()) - 0.5f;
        const auto dz = pow(10.0f, -zoomAnimationInfo.targetLogZoomOffsetAim);

        const auto [re, im] =
                offsetConversion(settings.fractal.general.logZoom, settings.render.display.clarityMultiplier, mix, miy);
        double &logZoom = settings.fractal.general.logZoom;
        fixed_point_complex &center = settings.fractal.reference.center;
        const int64_t exp10 = Perturbator::getExp10WithSettings(settings.fractal.reference, logZoom);
        center.set_exp10(exp10);

        const double mz = pow(10.0, -logIncrement);
        logZoom += logIncrement;
        const fixed_point_complex add(re * dex(1 - mz), im * dex(1 - mz), exp10);
        fixed_point_complex::add(center, center, add);

        zoomAnimationInfo.changeZoomAim(logIncrement, glm::vec2{mxr * dz * (mz - 1), myr * dz * (1 - mz)});
        requests.requestRecompute();
    }


    void RFF2::applyDefaultSettings() {
        rootWindowContext->core.getLogicalDevice().waitDeviceIdle();
        settings = genDefaultSettings();
    }


    void RFF2::applyCreateImage() {
        const uint32_t frameIndex = renderer->getFrameIndex();
        rootWindowContext->getSyncObject().getFence(frameIndex).wait();

        if (requests.createImageRequestedFilename.empty()) {
            const auto path = IOUtilities::ioFileDialog(Constants::File::DESC_IMAGE, IOUtilities::SAVE_FILE,
                                                        Constants::File::EXT_IMAGE);

            if (path == nullptr)
                return;

            requests.createImageRequestedFilename = path->string();
        }
        const auto &imgCtx = rootWindowContext->getSharedImageContext().getImageContextMF(
                SharedImageContextIndices::MF_MAIN_RENDER_IMAGE_SECONDARY)[frameIndex];

        vkh::BufferContext bufCtx = vkh::BufferContext::createContext(
                rootWindowContext->core,
                {
                        .size = imgCtx.capacity,
                        .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                        .properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                });
        vkh::BufferContext::mapMemory(rootWindowContext->core, bufCtx);
        // NEW COMMAND BUFFER
        {
            const auto executor =
                    vkh::ScopedNewCommandBufferExecutor(rootWindowContext->core, rootWindowContext->getCommandPool());
            vkh::BarrierUtils::cmdImageMemoryBarrier(
                    executor.getCommandBuffer().getCommandBufferHandle(), imgCtx.image, VK_ACCESS_SHADER_WRITE_BIT,
                    VK_ACCESS_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                    VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_ASPECT_COLOR_BIT, 0, 1,
                    VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
            vkh::BufferImageContextUtils::cmdCopyImageToBuffer(executor.getCommandBuffer(), imgCtx, bufCtx);
        }

        auto img = cv::Mat(static_cast<int>(imgCtx.extent.height), static_cast<int>(imgCtx.extent.width), CV_16UC4,
                           bufCtx.mappedMemory);
        cv::cvtColor(img, img, cv::COLOR_RGBA2BGRA);
        cv::imwrite(requests.createImageRequestedFilename, img);
        vkh::BufferContext::unmapMemory(rootWindowContext->core, bufCtx);
        vkh::BufferContext::destroyContext(rootWindowContext->core, bufCtx);
    }

    void RFF2::invokeUpdaters() {
        static double time = rootWindowContext->getWindow()->getTime();
        const double t = rootWindowContext->getWindow()->getTime();
        const double dt = t - time;
        time = t;

        if (updateFractalFrame && !zoomAnimationInfo.animationReserved && !zoomAnimationInfo.dragging) {
            if (recomputeFirstRefresh) {
                recomputeFirstRefresh = false;
                renderer->captureSnapshot = true;
            }

            renderer->updateStagingBuffer |= renderer->pixelIterationBuffer->fill();
            renderer->displayModular();

            renderer->descriptorStorage->iteration->applyLogMaxIteration();
            zoomAnimationInfo.reset();
        }

        zoomAnimationInfo.update(dt);

        renderer->descriptorStorage->smoothZoom->set(zoomAnimationInfo.targetMouseDragOffset +
                                                             zoomAnimationInfo.targetMouseZoomOffset,
                                                     zoomAnimationInfo.targetLogZoomOffset);
    }

    void RFF2::applyShaderSettings(const Settings &s) const {
        using namespace SharedDescriptorTemplate;
        vkh::Core &core = rootWindowContext->core;
        core.getLogicalDevice().waitDeviceIdle();

        renderer->descriptorStorage->palette->set(s.shader.palette);
        renderer->descriptorStorage->stripe->set(s.shader.stripe);
        renderer->descriptorStorage->color->set(s.shader.color);
        renderer->descriptorStorage->fog->set(s.shader.fog);
        renderer->descriptorStorage->bloom->set(s.shader.bloom);
        renderer->descriptorStorage->noiseReduction->set(s.shader.noiseReduction);
        if (renderer->pixelIterationBuffer->applyShader(s.shader)) {
            renderer->updateStagingBuffer |= renderer->pixelIterationBuffer->fill();
            renderer->displayModular();
        } else {
            renderer->displayAutoInterval();
        }
#ifdef USE_EXPERIMENTAL_3D
        renderer->descriptorStorage->camera3d->set(s.shader.fractal3D);
        renderer->descriptorStorage->fractal3d->set(s.shader.fractal3D);
#endif
    }

    void RFF2::refreshResizeParams(const VkExtent2D swapchainExtent) const {
        const uint16_t iw = calcIterationBufferWidth(settings);
        const uint16_t ih = calcIterationBufferHeight(settings);
        const auto &[dWidth, dHeight] =
                RendererUtils::getBlurredImageExtent(swapchainExtent, settings.render.display.clarityMultiplier);
        const auto &[sWidth, sHeight] = rootWindowContext->getSwapchain().getSwapchainExtent();
        const bool useModular = useModularIteration(settings);

        // shared
        renderer->descriptorStorage->batchResult->resizeBatchResultBuffer(rootWindowContext->getCommandPool(), iw, ih);
        renderer->descriptorStorage->iteration->resetIterationBuffer(rootWindowContext->getCommandPool(), iw, ih);

        // unique
        renderer->rccDownsample->downsample->setRescaledResolution(GPCDownsampleForBlur::DESC_INDEX_RESAMPLE_IMAGE_FOG,
                                                                   {dWidth, dHeight});
        renderer->rccDownsample->downsample->setRescaledResolution(
                GPCDownsampleForBlur::DESC_INDEX_RESAMPLE_IMAGE_BLOOM, {dWidth, dHeight});
        renderer->rccPresentPrepare->resample->setRescaledResolution({sWidth, sHeight});

#ifdef USE_EXPERIMENTAL_3D
        renderer->rg1->fractal3d->resetPiplineVI(iw, ih);
#endif
        renderer->computeIterateFloat->setExtent({.width = iw, .height = ih});
        renderer->computeIterateFex->setExtent({.width = iw, .height = ih});
        renderer->computeHNREIterateFloat->setExtent({.width = iw, .height = ih});
        renderer->computeHNREIterateFex->setExtent({.width = iw, .height = ih});
        renderer->computeHNREGeneralIterateFloat->setExtent({.width = iw, .height = ih});
        renderer->computeHNREGeneralIterateFex->setExtent({.width = iw, .height = ih});
        renderer->computeIgnoreIsolated->setExtent({.width = iw, .height = ih});

        //visible buffer
        renderer->pixelIterationBuffer->resize(iw, ih, useModular);
        renderer->displayModular();
        renderer->lastFrameIndex.reset();
        renderer->updateStagingBuffer = true;
    }

    void RFF2::refreshModularIteration() {
        const bool useModular = useModularIteration(settings);
        const auto &buffer = renderer->pixelIterationBuffer;
        if (buffer->isUsingModular() == useModular)
            return;

        // the render threads are writing to the buffers
        state.cancel();
        rootWindowContext->core.getLogicalDevice().waitDeviceIdle();

        const bool filled = !buffer->isDefaultRemained();
        buffer->setUseModular(useModular);
        if (filled)
            buffer->fill();

        // the previous image must be kept until the first refresh
        renderer->displayModular(filled);
        renderer->updateStagingBuffer = true;
    }

    void RFF2::registerRenderers() {
        renderer = registerRenderer<RFF2Renderer>(*engine, *rootWindowContext, settings, zoomAnimationInfo,
                                                  [this] { renderImGui(); });
        createImGuiContext(renderer->imguiRenderContext);
    }

    void RFF2::initImGui() {

        const ImGuiIO &io = ImGui::GetIO();
        const std::filesystem::path path =
                vkh::ExecutableUtils::getExecutableDirectory() / ".." / "res" / "IBMPlexSansKR-Medium.ttf";
        io.Fonts->AddFontFromFileTTF(path.string().data(), 20.0f, nullptr, io.Fonts->GetGlyphRangesKorean());

        ImGuiStyle &style = ImGui::GetStyle();

        style.Colors[ImGuiCol_FrameBg] = ImVec4(0.13f, 0.14f, 0.16f, 1.0f);
        style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.21f, 0.23f, 0.26f, 1.0f);
        style.Colors[ImGuiCol_FrameBgActive] = ImVec4(0.28f, 0.30f, 0.33f, 1.0f);

        style.Colors[ImGuiCol_WindowBg] = ImVec4(0.06f, 0.07f, 0.09f, 1.0f);
        style.Colors[ImGuiCol_TitleBg] = ImVec4(0.06f, 0.07f, 0.08f, 1.0f);
        style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.12f, 0.14f, 0.18f, 1.0f);
        style.Colors[ImGuiCol_Border] = ImVec4(0.21f, 0.23f, 0.26f, 1.0f);
        style.Colors[ImGuiCol_Button] = ImVec4(0.21f, 0.23f, 0.26f, 1.0f);
        style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.25f, 0.27f, 0.3f, 1.0f);
        style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.16f, 0.17f, 0.19f, 1.0f);
        style.Colors[ImGuiCol_SliderGrab] = ImVec4(0.24f, 0.50f, 0.95f, 1.0f);
        style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(0.34f, 0.60f, 1.00f, 1.0f);
        style.Colors[ImGuiCol_CheckMark] = ImVec4(0.24f, 0.50f, 0.95f, 1.0f);

        style.Colors[ImGuiCol_Tab] = ImVec4(0.18f, 0.18f, 0.20f, 1.0f);
        style.Colors[ImGuiCol_TabHovered] = ImVec4(0.24f, 0.50f, 0.95f, 1.0f);
        style.Colors[ImGuiCol_TabSelected] = ImVec4(0.24f, 0.50f, 0.95f, 1.0f);
        style.Colors[ImGuiCol_TabDimmed] = ImVec4(0.16f, 0.16f, 0.17f, 1.0f);
        style.Colors[ImGuiCol_TabDimmedSelected] = ImVec4(0.20f, 0.20f, 0.22f, 1.0f);

        style.WindowRounding = 8.0f;
        style.ChildRounding = 4.0f;
        style.FrameRounding = 6.0f;
        style.GrabRounding = 6.0f;
        style.PopupRounding = 8.0f;
        style.TabRounding = 6.0f;
        style.ScrollbarRounding = 8.0f;

        style.FrameBorderSize = 0.0f;
        style.WindowBorderSize = 0.0f;
        style.ChildBorderSize = 0.0f;
    }


    void RFF2::renderImGui() {

        renderControlImGui();
        renderStatusImGui();
    }


    void RFF2::renderControlImGui() {
        if (!showControl)
            return;
        ImGui::SetNextWindowSizeConstraints(ImVec2(300, 200), ImVec2(1920, 1080));
        ImGui::Begin("Control", nullptr);
        if (ImGui::BeginTabBar("Control")) {
            if (ImGuiUtils::BeginTabItem("File")) {
                FnFile::saveShader(*this);
                FnFile::saveMap(*this);
                FnFile::saveImage(*this);
                FnFile::saveLocation(*this);
                FnFile::loadShader(*this);
                FnFile::loadMap(*this);
                FnFile::loadLocation(*this);
                FnFile::autoSaveBackup(*this);
                ImGuiUtils::EndTabItem();
            }
            if (ImGuiUtils::BeginTabItem("Fractal")) {
                FnFractal::reference(*this);
                FnFractal::iterations(*this);
                FnFractal::mpa(*this);
                FnFractal::automaticIterations(*this);
                FnFractal::absoluteIterationMode(*this);
                FnFractal::hnre(*this);

                ImGuiUtils::EndTabItem();
            }
            if (ImGuiUtils::BeginTabItem("Render")) {
                FnRender::setResolutionProperties(*this);
                FnRender::setRenderProperties(*this);
                FnRender::setComputeShader(*this);
                ImGuiUtils::EndTabItem();
            }
            if (ImGuiUtils::BeginTabItem("Presets")) {
                FnPreset::calculation(*this);
                FnPreset::render(*this);
                FnPreset::resolution(*this);
                FnPreset::shader(*this);

                ImGuiUtils::EndTabItem();
            }
            if (ImGuiUtils::BeginTabItem("Shader")) {
                FnShader::palette(*this);
                FnShader::stripe(*this);
                FnShader::surface(*this);
                FnShader::color(*this);
                FnShader::fog(*this);
                FnShader::bloom(*this);
                FnShader::noiseReduction(*this);
#ifdef USE_EXPERIMENTAL_3D
                FnShader::fractal3D(*this);
#endif
                ImGuiUtils::EndTabItem();
            }
            if (ImGuiUtils::BeginTabItem("Video")) {
                FnVideo::dataSettings(*this);
                FnVideo::animationSettings(*this);
                FnVideo::exportSettings(*this);
                FnVideo::generateVidKeyframes(*this);
                FnVideo::exportZoomingVideo(*this);
                ImGuiUtils::EndTabItem();
            }
            if (ImGuiUtils::BeginTabItem("Explore")) {
                FnExplore::recompute(*this);
                FnExplore::regenerateApprox(*this);
                FnExplore::reset(*this);
                FnExplore::cancelRender(*this);
                FnExplore::moveCursorToCenter(*this);
                FnExplore::reuseReference(*this);
                FnExplore::moveToCenter(*this);
                FnExplore::goToOriginalReference(*this);
                FnExplore::locateCenteredReference(*this);
                FnExplore::locateMinibrot(*this);
                ImGuiUtils::EndTabItem();
            }
            ImGui::EndTabBar();
        }

        ImGui::End();
    }

    void RFF2::renderStatusImGui() {

        const float height = ImGui::GetTextLineHeight() + ImGui::GetStyle().WindowPadding.y * 2;

        ImGui::SetNextWindowPos(ImVec2(0, ImGui::GetIO().DisplaySize.y - height));
        ImGui::SetNextWindowSize(ImVec2(ImGui::GetIO().DisplaySize.x, height));

        ImGui::Begin("##StatusBar", nullptr,
                     ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

        if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            showControl = !showControl;
        }

        ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
        if (ImGui::BeginTable("StatusBarTable", static_cast<int>(statusInfos.size()), ImGuiTableFlags_BordersInner)) {
            for (auto &statusInfo: statusInfos) {
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(statusInfo.status.c_str());

                if (ImGui::IsItemHovered() && !statusInfo.tooltip.empty()) {
                    ImGui::BeginTooltip();
                    ImGui::TextUnformatted(statusInfo.tooltip.c_str());
                    ImGui::EndTooltip();
                }
            }
            ImGui::EndTable();
        }

        ImGui::PopStyleVar();
        ImGui::End();
    }

    void RFF2::refreshSharedImgContexts(const VkExtent2D extent) {
        using namespace SharedImageContextIndices;
        auto &sharedImg = rootWindowContext->getSharedImageContext();
        sharedImg.cleanupContexts();
        auto iiiGetter = [](const VkExtent2D ex, const VkFormat format, const VkImageUsageFlags usage) {
            return vkh::ImageInitInfo{
                    .imageType = VK_IMAGE_TYPE_2D,
                    .imageViewType = VK_IMAGE_VIEW_TYPE_2D,
                    .imageFormat = format,
                    .extent = {.width = ex.width, .height = ex.height, .depth = 1},
                    .useMipmap = VK_FALSE,
                    .arrayLayers = 1,
                    .samples = VK_SAMPLE_COUNT_1_BIT,
                    .imageTiling = VK_IMAGE_TILING_OPTIMAL,
                    .usage = usage,
                    .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                    .properties = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            };
        };

        const auto internalImageExtent =
                RendererUtils::getInternalImageExtent(extent, settings.render.display.clarityMultiplier);
        const auto blurredImageExtent =
                RendererUtils::getBlurredImageExtent(extent, settings.render.display.clarityMultiplier);

        sharedImg.appendMultiframeImageContext(MF_MAIN_RENDER_IMAGE_PRIMARY,
                                               iiiGetter(internalImageExtent, VK_FORMAT_R16G16B16A16_UNORM,
                                                         VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                                                                 VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT |
                                                                 VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                                                                 VK_IMAGE_USAGE_SAMPLED_BIT));
        sharedImg.appendImageContext(MAIN_RENDER_IMAGE_SNAPSHOT,
                                     iiiGetter(internalImageExtent, VK_FORMAT_R16G16B16A16_UNORM,
                                               VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT));
        sharedImg.appendMultiframeImageContext(
                MF_MAIN_RENDER_IMAGE_SECONDARY,
                iiiGetter(internalImageExtent, VK_FORMAT_R16G16B16A16_UNORM,
                          VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT |
                                  VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT));
        sharedImg.appendMultiframeImageContext(
                MF_MAIN_RENDER_IMAGE_DEPTH,
                iiiGetter(internalImageExtent, VK_FORMAT_D32_SFLOAT, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT));
        sharedImg.appendMultiframeImageContext(MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_PRIMARY,
                                               iiiGetter(blurredImageExtent, VK_FORMAT_R8G8B8A8_UNORM,
                                                         VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                                                                 VK_IMAGE_USAGE_SAMPLED_BIT |
                                                                 VK_IMAGE_USAGE_STORAGE_BIT));
        sharedImg.appendMultiframeImageContext(MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_SECONDARY,
                                               iiiGetter(blurredImageExtent, VK_FORMAT_R8G8B8A8_UNORM,
                                                         VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                                                                 VK_IMAGE_USAGE_SAMPLED_BIT |
                                                                 VK_IMAGE_USAGE_STORAGE_BIT));
    }

    void RFF2::overwriteMatrixFromMap(const RFFDynamicMapBinary &map) const {
        rootWindowContext->core.getLogicalDevice().waitDeviceIdle();
        const uint32_t iw = getIterationBufferWidth();
        const uint32_t ih = getIterationBufferHeight();
        if (iw != map.width || ih != map.height) {
            vkh::logger::log_err("Map size mismatch, {}x{} required but provided {}x{}", iw, ih, map.width, map.height);
            return;
        }

        renderer->descriptorStorage->iteration->setLogMaxIteration(map.logMaxIteration);
        renderer->descriptorStorage->iteration->applyLogMaxIteration();

        renderer->pixelIterationBuffer->overwriteAll(map.logIterations, map.periodMat, map.iterations,
                                                     map.decIterations, map.logMaxIteration);
        renderer->pixelIterationBuffer->fill();
        renderer->displayModular();
        renderer->updateStagingBuffer = true;
    }

    std::filesystem::path RFF2::getBackupPath(const char *ext) {
        return vkh::ExecutableUtils::getExecutableDirectory() /
               std::format("{}.{}", Constants::File::BACKUP_FILE_NAME, ext);
    }


    void RFF2::saveBackup(const FractalSettings &frt) const {
        auto path = getBackupPath(Constants::File::EXT_LOCATION);
        saveCurrentLocation(path, frt);
        path = getBackupPath(Constants::File::EXT_SHADER);
        saveCurrentShader(path);
    }

    void RFF2::saveCurrentLocation(const std::filesystem::path &path, const FractalSettings &frt) {
        const auto &center = frt.reference.center;

        RFFBinary::exportFile(RFFLocationBinary(frt.general.logZoom, center.real.to_string(), center.imag.to_string(),
                                                frt.perturbation.logMaxIteration, frt.hnre.hnrePeriodRequests,
                                                frt.hnre.hnreInterferenceTolerancePower),
                              path);
    }


    void RFF2::saveCurrentShader(const std::filesystem::path &path) const {
        auto shd = settings.shader; // clone the settings
        RFFBinary::exportFile(RFFShaderBinary(std::move(shd)), path);
    }

    void RFF2::loadShader(const std::filesystem::path &path) {
        const auto shaderBinary = RFFBinary::importFile<RFFShaderBinary>(path);
        settings.shader = shaderBinary.shaderSettings;
        requests.requestShader();
    }


    void RFF2::loadLocation(const std::filesystem::path &path) {
        auto locationBinary = RFFBinary::importFile<RFFLocationBinary>(path);
        if (locationBinary.real.empty() || locationBinary.imag.empty())
            return; // failed to load

        settings.fractal.reference.center = fixed_point_complex(
                locationBinary.real, locationBinary.imag,
                Perturbator::getExp10WithSettings(settings.fractal.reference, locationBinary.logZoom));
        settings.fractal.general.logZoom = locationBinary.logZoom;
        settings.fractal.perturbation.logMaxIteration = locationBinary.logMaxIteration;
        std::swap(settings.fractal.hnre.hnrePeriodRequests, locationBinary.hnrePeriodRequests);
        settings.fractal.hnre.hnreInterferenceTolerancePower = locationBinary.hnreInterferenceTolerancePower;
        settings.fractal.hnre.lockLocationForHNRELoop = false;
        requests.requestRecompute();
    }

    int16_t RFF2::getMouseXOnIterationBuffer(const int mx) const {
        const float multiplier = settings.render.display.clarityMultiplier;
        return static_cast<int16_t>(static_cast<float>(mx) * multiplier);
    }

    int16_t RFF2::getMouseYOnIterationBuffer(const int my) const {
        const float multiplier = settings.render.display.clarityMultiplier;
        return static_cast<int16_t>(static_cast<float>(getIterationBufferHeight()) -
                                    static_cast<float>(my) * multiplier);
    }

    void RFF2::askBackupLoad() {
        auto path = getBackupPath(Constants::File::EXT_LOCATION);
        if (std::filesystem::exists(path) &&
            vkh::logger::messagebox_yn("Info", "Last rendered data has been found. Do you want to load it?")) {
            if (!std::filesystem::exists(path))
                return; // user deleted file manually

            loadLocation(path);

            // also load shaders
            path = getBackupPath(Constants::File::EXT_SHADER);
            if (std::filesystem::exists(path))
                loadShader(path);
        }
    }

    void RFF2::recomputeThreaded(RecomputeMode recomputeMode) {

        // clone the settings here, because they are changed by this thread
        state.createThread([this, recomputeMode, s = this->settings]() mutable {
            const FractalSettings requested = s.fractal;
            const auto start = rootWindowContext->getWindow()->getTime();
            bool success = false;

            try {
                updateFractalFrame = false;
                matchSettingsBeforeCreatingRenderData(s);
                switch (recomputeMode) {
                    using enum RecomputeMode;
                    case ALL: {
                        if (s.fractal.hnre.lockLocationForHNRELoop && !isLoopAvailable(s.fractal)) {
                            this->settings.fractal.hnre.lockLocationForHNRELoop = false;
                            s.fractal.hnre.lockLocationForHNRELoop = false;
                            vkh::logger::log_err("The captured periods cannot be repeated! All of them must be used at "
                                                 "the current zoom without going down to the lower level, and the last one "
                                                 "must be located at the nucleus.");
                        }
                        if (s.fractal.reference.reuse && !s.fractal.hnre.lockLocationForHNRELoop &&
                            isReferenceTooDeep(s)) {
                            this->settings.fractal.reference.reuse = false;
                            s.fractal.reference.reuse = false;
                            vkh::logger::log("The reference is too deep to reuse, so it is generated again.");
                        }
                        const RFFResult r = prepareRenderData(start, s);
                        if (r == RFFResults::ERROR_NULL) {
                            this->settings.fractal.reference.reuse = false;
                            vkh::logger::log_err("Do not reuse Reference during reference calculation!");
                            requests.requestRecompute();
                            break;
                        }

                        success = r == RFFResults::SUCCESS;
                        break;
                    }
                    case APPROX: {
                        if (!renderData) {
                            vkh::logger::log_err("Do not request \"recreate Approximation\" for incomplete reference!");
                            break;
                        }

                        renderData->fractalSettings.mpa = s.fractal.mpa;
                        // it can only be cancelled, because the reference is always completed
                        success = renderData->regenerateApprox(getFnCreatingTable(start)) == RFFResults::SUCCESS;
                        break;
                    }
                    default:
                        throw vkh::exception_invalid_args("Unknown recompute mode");
                }

                if (success) {
                    loadSettingsFromRenderData(s);
                    beforeIterationFill(s, requested);
                    success = fillIteration(start, s);
                }
            } catch (allocation_cancelled &) {
                vkh::logger::log("Memory allocation cancelled by user");
            } catch (allocation_failed &) {
                vkh::logger::log("Memory allocation failed");
            }

            afterComputeFinally(success);
        });
    }

    void RFF2::moveCursorToCenter() const {
        const auto data = getCurrentRenderData();
        if (!data || settings.fractal.hnre.lockLocationForHNRELoop)
            return;

        const ReferenceDataBase &reference = *data->getReference();
        const int64_t exp10 =
                Perturbator::getExp10WithSettings(settings.fractal.reference, settings.fractal.general.logZoom);
        auto offDex = static_cast<complex<dex>>(reference.hnreApproximateNucleusOffset(exp10));
        {
            std::scoped_lock lock(requests.recomputeMutex);
            offDex -= data->offset;
        }

        const auto [width, height] = rootWindowContext->getSwapchain().getSwapchainExtent();

        // multiplying 1.01 to attract reference center to client center
        const std::array<int, 2> ib = iterationBufferConversion(
                settings.fractal.general.logZoom, settings.render.display.clarityMultiplier, offDex * dex(1.01));

        if (ib[0] >= 0 && ib[1] >= 0 && ib[0] < width && ib[1] < height) {
            moveCursor(ib[0], ib[1]);
        }
    }

    void RFF2::beforeIterationFill(const Settings &s, const FractalSettings &requested) const {
        if (settings.explore.autoMoveCursorToCenter) {
            moveCursorToCenter();
        }

        renderer->descriptorStorage->iteration->setLogMaxIteration(s.fractal.perturbation.logMaxIteration);

        // the zoom of the loop is not available as the location
        if (settings.file.autoSaveBackup && !requested.hnre.lockLocationForHNRELoop)
            saveBackup(requested);

        assert(renderData->getReference());
        renderer->pixelIterationBuffer->reloadIterationBuf(renderData->getPeriodMat(),
                                                           s.fractal.perturbation.logMaxIteration,
                                                           !s.render.computeShader.use);
        renderer->pixelIterationBuffer->fillDefault();
    }

    void RFF2::matchSettingsBeforeCreatingRenderData(Settings &s) {
        if (s.render.computeShader.use) {
            s.fractal.reference.sync.referenceSynchronizationInterval = 1;
            s.fractal.reference.compression.minCompressSize = 0;
        }
    }

    void RFF2::loadSettingsFromRenderData(Settings &s) const { s.fractal = renderData->fractalSettings; }

    bool RFF2::isReferenceTooDeep(const Settings &s) const {
        if (!renderData || !renderData->getReference())
            return false;
        const ReferenceDataBase &reference = *renderData->getReference();
        const dex dcMax = calcDcMax(s.fractal.general.logZoom, s.render.display.clarityMultiplier);
        return reference.hnreCount() > 1 && dcMax > reference.dcMax &&
               reference.calcHighestDcMax(dcMax) > dex(Constants::Fractal::HNRE_MAX_DC_RADIUS);
    }

    bool RFF2::isLoopAvailable(const FractalSettings &frt) const {
        const auto data = getCurrentRenderData();
        return data && data->getReference() &&
               data->fractalSettings.hnre.hnrePeriodRequests.getRaw() == frt.hnre.hnrePeriodRequests.getRaw() &&
               data->isLoopAvailable();
    }

    RFFResult RFF2::prepareLoop(const double startTime, const Settings &s, const dex dcMax) {
        const bool computeShader = s.render.computeShader.use;
        const auto isType = [this]<typename T>(std::type_identity<T>) {
            return dynamic_cast<const T *>(renderData.get()) != nullptr;
        };
        // the scale between the levels can be out of range of float
        const bool available = computeShader ? isType(std::type_identity<FexMB2RenderData>())
                                             : isType(std::type_identity<DoubleMB2RenderData>()) ||
                                                       isType(std::type_identity<DexMB2RenderData>());

        if (!available) {
            const ReferenceDataBase &reference = *renderData->getReference();
            const double logZoom = reference.generalSettings.logZoom;
            FractalSettings frt = s.fractal;
            frt.general.logZoom = logZoom;
            frt.reference.center = reference.c;
            frt.hnre.lockLocationForHNRELoop = false; // the rows are repeated after that

            const double logZoomTest =
                    computeShader ? std::max(logZoom, Constants::Fractal::COMPUTESHADER_ZOOM_THRESHOLD + 1) : logZoom;

            if (const RFFResult r = createAppropriateRenderData(
                        computeShader, logZoomTest, startTime, frt, reference.dcMax,
                        Perturbator::getExp10WithSettings(frt.reference, logZoom), reference.calcTotalLength());
                r != RFFResults::SUCCESS) {
                // the loop has no reference anymore, and its zoom is not available as the location
                settings.fractal.hnre.lockLocationForHNRELoop = false;
                settings.fractal.general.logZoom = logZoom;
                return r;
            }
        }

        renderData->fractalSettings.hnre.lockLocationForHNRELoop = true;
        renderData->fractalSettings.general.logZoom = s.fractal.general.logZoom;
        renderData->fractalSettings.perturbation = s.fractal.perturbation;
        renderData->dcMax = dcMax;
        return renderData->regenerateApprox(getFnCreatingTable(startTime));
    }

    RFFResult RFF2::prepareRenderData(const double startTime, const Settings &s) {

        if (state.interruptRequested())
            return RFFResults::CANCELLED;

        const auto &frt = s.fractal;
        const double logZoom = frt.general.logZoom;

        setStatusMessage(Constants::Status::ZOOM_STATUS, std::format("Zoom : {}", Utilities::logToString(logZoom)));

        const dex dcMax = calcDcMax(logZoom, settings.render.display.clarityMultiplier);

        static size_t capacity = 0;
        if (renderData && renderData->getReference()) {
            capacity = renderData->getReference()->calcTotalLength();
        }


        if (state.interruptRequested())
            return RFFResults::CANCELLED;


        const int64_t exp10 = Perturbator::getExp10WithSettings(settings.fractal.reference, logZoom);
        if (frt.hnre.lockLocationForHNRELoop) {
            if (const RFFResult r = prepareLoop(startTime, s, dcMax); r != RFFResults::SUCCESS)
                return r;
        } else if (frt.reference.reuse) {
            if (!renderData || !renderData->getReference()) {
                return RFFResults::ERROR_NULL;
            }
            renderData->fractalSettings.hnre.lockLocationForHNRELoop = false;

            // the previous generation of the table was cancelled, or it was generated for the loop
            if (!renderData->getPerturbator() || !renderData->loopChains.empty()) {
                if (const RFFResult r = renderData->regenerateApprox(getFnCreatingTable(startTime));
                    r != RFFResults::SUCCESS) {
                    return r;
                }
            }
            std::scoped_lock lock(requests.recomputeMutex);
            if (const RFFResult r = renderData->translate(frt.general.logZoom, frt.perturbation, frt.reference.center);
                r != RFFResults::SUCCESS) {
                return r;
            }
        } else {
            if (const RFFResult r = createAppropriateRenderData(s.render.computeShader.use, logZoom, startTime, frt,
                                                                dcMax, exp10, capacity);
                r != RFFResults::SUCCESS) {
                return r;
            }
        }

        // sync settings

        const ReferenceDataBase &reference = *renderData->getReference();
        const size_t refLength = reference.calcTotalLength();
        const size_t mpaLen = memoryPool ? memoryPool->mpaTable.sizeUsed : 0;
        const dex period = renderData->getMergedPeriod();

        setStatusMessage(Constants::Status::PERIOD_STATUS, periodToStatusString(period));

        setTooltipMessage(Constants::Status::PERIOD_STATUS,
                          std::format("Reference Size : {}\nMP-Approx Size : {}", Utilities::formatThousands(refLength),
                                      Utilities::formatThousands(mpaLen)));
        if (state.interruptRequested())
            return RFFResults::CANCELLED;

        return RFFResults::SUCCESS;
    }


    std::string RFF2::periodToStatusString(const dex period) {
        return std::format("Period : {}", Utilities::numToString(period));
    }

    void RFF2::clearOtherComputeShaders(const vkh::ComputePipelineConfigurator *target) const {
        const auto clear = [this, target](const auto *iterate) {
            if (iterate != target)
                iterate->clearMeta(*computeShaderManager->commandPool);
        };
        clear(renderer->computeIterateFloat);
        clear(renderer->computeIterateFex);
        clear(renderer->computeHNREIterateFloat);
        clear(renderer->computeHNREIterateFex);
        clear(renderer->computeHNREGeneralIterateFloat);
        clear(renderer->computeHNREGeneralIterateFex);
    }

    bool RFF2::fillIteration(const double startTime, const Settings &s) {

        if (state.interruptRequested())
            return false;

        const auto floatDat = dynamic_cast<FloatMB2RenderData *>(renderData.get());
        const auto fexDat = dynamic_cast<FexMB2RenderData *>(renderData.get());
        const auto doubleDat = dynamic_cast<DoubleMB2RenderData *>(renderData.get());
        const auto dexDat = dynamic_cast<DexMB2RenderData *>(renderData.get());
        if (s.render.computeShader.use && renderData->getReference()) {
            const ReferenceDataBase &reference = *renderData->getReference();
            const bool special = renderData->fractalSettings.hnre.hnreInterferenceTolerancePower == 0;
            if (special && reference.chainCount() != reference.hnreCount()) {
                Utilities::updateNotice("\"Compute shader\" feature in HNRE-Special reference with non-diagonal periods");
                return false;
            }

            renderer->rg0->iterationPalette->setPerturbationMainIterator(PerturbationMainIterator::GPU);
            if (floatDat && reference.hnreCount() == 1) {
                fillIterationComputeShader(renderer->computeIterateFloat, startTime, s);
            } else if (floatDat && special) {
                fillIterationComputeShader(renderer->computeHNREIterateFloat, startTime, s);
            } else if (floatDat) {
                fillIterationComputeShader(renderer->computeHNREGeneralIterateFloat, startTime, s);
            } else if (fexDat && reference.hnreCount() == 1) {
                fillIterationComputeShader(renderer->computeIterateFex, startTime, s);
            } else if (fexDat && special) {
                fillIterationComputeShader(renderer->computeHNREIterateFex, startTime, s);
            } else if (fexDat) {
                fillIterationComputeShader(renderer->computeHNREGeneralIterateFex, startTime, s);
            } else {
                vkh::logger::log_err(
                        "Invalid perturbation state! please turn off reuse reference and press 'recompute'");
            }
        } else {
            renderer->rg0->iterationPalette->setPerturbationMainIterator(PerturbationMainIterator::CPU);
            clearOtherComputeShaders(nullptr);
            computeShaderManager->resetRawIterationBuffer(0);
            if (doubleDat) {
                fillIterationMultithreaded(*doubleDat->perturbator, startTime, s);
            } else if (dexDat) {
                fillIterationMultithreaded(*dexDat->perturbator, startTime, s);
            } else {
                vkh::logger::log_err(
                        "Invalid perturbation state! please turn off reuse reference and press 'recompute'");
            }
        }

        if (state.interruptRequested()) {
            return false;
        }

        const IterationRange range = renderer->pixelIterationBuffer->getIterationRange();
        setTooltipMessage(Constants::Status::ITERATION_STATUS,
                          range.isEmpty() ? "Min : -\nMax : -"
                                          : std::format("Min : {}\nMax : {}",
                                                        Utilities::numToString(rff_math::exp10(range.logMin)),
                                                        Utilities::numToString(rff_math::exp10(range.logMax))));

        setStatusMessage(Constants::Status::RENDER_STATUS, "Done");
        return true;
    }

    void RFF2::afterComputeFinally(const bool success) {
        if (!success) {
            // vkh::logger::log("Recompute cancelled.");
        }
        auto expected = ComputeState::RUNNING;
        requests.recomputeRequestedState.compare_exchange_strong(expected, success ? ComputeState::IDLE
                                                                                   : ComputeState::CANCELLED);
        backgroundThreads.notifyAll();
    }
} // namespace merutilm::rff2
