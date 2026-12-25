//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#include "VideoKeyframe.hpp"

#include <algorithm>
#include <cmath>
#include <span>

#include "../algorithm/IterationGradient.hpp"
#include "../algorithm/PaletteLayerIteration.hpp"
#include "../parallel/ParallelRange.hpp"

namespace merutilm::rff2 {
    namespace {
        constexpr auto PALETTE_CHANNEL = static_cast<size_t>(ModularChannel::PALETTE);

        /**
         * All channels are inactive if the modular iteration is not used.
         * @param palette whether only the palette is active, or only the others are active
         */
        ModularIterationKey createKey(const Settings &settings, const bool palette) {
            if (!settings.fractal.perturbation.modularIteration)
                return {};
            ModularIterationKey key = ModularIterationKey::from(settings.shader);
            for (size_t i = 0; i < VIDEO_MODULAR_CHANNELS; ++i) {
                if (ModularIterationKey::isPalette(i) != palette) {
                    key.lengths[i] = 0;
                    key.automatic[i] = false;
                }
            }
            return key;
        }
    } // namespace

    IterationMapView VideoKeyframeMap::createView() const {
        return {.width = map->width,
                .height = map->height,
                .logIterations = map->logIterations,
                .iterations = map->iterations,
                .levels = map->hasRawIterations() ? map->periodMat.levels() : 0,
                .decIterations = map->decIterations,
                .logMaxIteration = map->logMaxIteration};
    }

    std::span<const double> VideoKeyframeMap::getChannel(const size_t channel) const {
        return modular[channel] == nullptr ? std::span<const double>() : std::span(*modular[channel]);
    }

    IterationRange VideoKeyframeMap::computeModular(const ModularIteration &modularIteration, const bool useModular,
                                                    const size_t paletteChannel) {
        const IterationMapView view = createView();
        if (!useModular)
            return IterationRange::from(view.logIterations, view.logMaxIteration);

        const size_t len = view.logIterations.size();
        const ModularIterationKey &key = modularIteration.getKey();
        std::array<std::span<double>, VIDEO_MODULAR_CHANNELS> out;
        for (size_t i = 0; i < VIDEO_MODULAR_CHANNELS; ++i) {
            if (key.isRemainder(i)) {
                const auto values = std::make_shared<std::vector<double>>(ParallelRange::createArray<double>(len));
                out[i] = *values;
                modular[i == PALETTE_CHANNEL ? paletteChannel : i] = values;
            }
        }
        return modularIteration.computeAll(out, view);
    }

    void VideoKeyframeMap::computeNextPalette(const ModularIteration &modularIteration, const bool useModular) {
        // the values depend on the base only if the interval is automatic, otherwise all palettes have the same values
        if (modularIteration.getKey().isDifference(PALETTE_CHANNEL)) {
            nextPaletteRange = computeModular(modularIteration, useModular, NEXT_PALETTE_CHANNEL);
        } else {
            modular[NEXT_PALETTE_CHANNEL] = modular[PALETTE_CHANNEL];
            nextPaletteRange = paletteRange;
        }
    }

    void VideoKeyframeMap::continuePalettes(const VideoKeyframeMap &previous, const bool finished) {
        for (size_t i = 0; i < VIDEO_MODULAR_CHANNELS; ++i) {
            if (ModularIterationKey::isPalette(i))
                modular[i] = previous.modular[i];
        }
        modular[NEXT_PALETTE_CHANNEL] = previous.modular[NEXT_PALETTE_CHANNEL];
        paletteRange = previous.paletteRange;
        nextPaletteRange = previous.nextPaletteRange;
        if (finished) {
            modular[PALETTE_CHANNEL] = modular[NEXT_PALETTE_CHANNEL];
            paletteRange = nextPaletteRange;
        }
    }

    void VideoKeyframeMap::continueStripe(const VideoKeyframeMap &previous) {
        for (const ModularChannel channel: {ModularChannel::STRIPE1, ModularChannel::STRIPE2}) {
            modular[static_cast<size_t>(channel)] = previous.modular[static_cast<size_t>(channel)];
        }
        range = previous.range;
    }

    void VideoKeyframeMap::generateIntervals(const ShaderSettings &shader, const ModularIterationKey &key,
                                             const IterationRange &wholeRange, const IterationRange &trimmedRange) {
        intervals = AutoIntervalRanges::from(key, wholeRange, trimmedRange,
                                             [this](const size_t channel, const size_t index) {
                                                 const std::span<const double> values = getChannel(channel);
                                                 return values.empty() ? AutoInterval::MODULAR_UNAVAILABLE
                                                                       : values[index];
                                             })
                            .createIntervals(AutoIntervalSource::from(shader));
    }

    VideoPalette VideoPalette::create(const uint32_t id, const std::shared_ptr<const RFFDynamicMapBinary> &map,
                                      const Settings &settings) {
        const ModularIterationKey key = createKey(settings, true);
        const auto source = PaletteDistributionSource::from(settings.shader.palette);
        VideoKeyframeMap target = {.map = map};
        const IterationMapView view = target.createView();

        ModularIteration iteration(key, map->periodMat);
        if (key.usesDifference())
            iteration.setBase(IterationBase::from(view));
        if (!iteration.getBase().isEmpty() && source.isRequired())
            PaletteDistribution::refineBase(iteration, view);

        // the values of the manual interval are not used by the distribution, so only the range is required
        const bool useModular = settings.fractal.perturbation.modularIteration && key.isDifference(PALETTE_CHANNEL);
        const IterationRange range = target.computeModular(iteration, useModular);
        VideoPalette result = {
                .id = id,
                .distribution = PaletteDistribution::from(source, iteration, view, target.getChannel(PALETTE_CHANNEL))};
        target.generateIntervals(settings.shader, key, range, result.distribution.range);
        result.interval = target.intervals[PALETTE_CHANNEL];
        result.normalIteration = std::move(iteration);
        return result;
    }

    VideoKeyframe VideoKeyframe::create(const std::filesystem::path &directory, const uint32_t id,
                                        const Settings &settings, const VideoKeyframe *previous) {
        // the normal map must be the zoomed map of the previous keyframe
        if (previous != nullptr && (previous->id != id + 1 || !previous->hasZoomed()))
            previous = nullptr;

        VideoKeyframe result;
        result.id = id;
        result.normal.map = previous != nullptr ? previous->zoomed.map : readMap(directory, id + 1);
        result.zoomed.map = previous != nullptr && previous->nextPalette.id == id ? previous->nextPaletteMap
                                                                                  : readMap(directory, id);
        result.generatePalettes(directory, settings, previous);
        result.generateIntervals(settings, previous);
        if (createKey(settings, false).isActive(static_cast<size_t>(ModularChannel::SLOPE)))
            result.generateGradients(previous);
        if (const ModularIterationKey key = createKey(settings, true); key.isPaletteLayered())
            result.generatePaletteLayers(key.paletteLayers, previous);
        return result;
    }

    double VideoKeyframe::getLogMaxIteration() const {
        return id == 0 ? normal.map->logMaxIteration
                       : std::min(normal.map->logMaxIteration, zoomed.map->logMaxIteration);
    }

    double VideoKeyframe::getPaletteRatio(const double frame) const {
        if (palette.id == nextPalette.id)
            return 0;
        // the frame is proportional to the logarithm of the zoom, and it is decreasing
        return std::clamp((palette.id - frame) / (palette.id - nextPalette.id), 0.0, 1.0);
    }

    void VideoKeyframe::releaseModular() { normal.modular = {}; }

    std::shared_ptr<const RFFDynamicMapBinary> VideoKeyframe::readMap(const std::filesystem::path &directory,
                                                                      const uint32_t mapID) {
        // DEFAULT is const, so the conditional operator copies the map instead of moving it
        if (mapID == 0)
            return std::make_shared<const RFFDynamicMapBinary>(RFFDynamicMapBinary::DEFAULT);
        return std::make_shared<const RFFDynamicMapBinary>(RFFDynamicMapBinary::readByID(directory, mapID));
    }

    void VideoKeyframe::generateIntervals(const Settings &settings, const VideoKeyframe *previous) {
        const ShaderSettings &shader = settings.shader;
        const bool useModular = settings.fractal.perturbation.modularIteration;
        const ModularIterationKey key = createKey(settings, false);
        ModularIteration iteration(key, normal.map->periodMat);
        if (key.usesDifference())
            iteration.setBase(IterationBase::from(normal.createView()));

        // the automatic intervals are based on the other pixel for each keyframe, so the values are not the same
        if (previous != nullptr && !key.usesDifference())
            normal.continueStripe(previous->zoomed);
        else
            normal.range = normal.computeModular(iteration, useModular);
        normal.generateIntervals(shader, key, normal.range, {});
        if (hasZoomed()) {
            zoomed.range = zoomed.computeModular(changeMap(iteration, normal, zoomed), useModular);
            zoomed.generateIntervals(shader, key, zoomed.range, {});
        }
        continueIntervals(AutoIntervalSource::from(shader), key.lengths, previous);
    }

    void VideoKeyframe::generatePalettes(const std::filesystem::path &directory, const Settings &settings,
                                         const VideoKeyframe *previous) {
        const ShdPaletteSettings &shader = settings.shader.palette;
        const bool useModular = settings.fractal.perturbation.modularIteration;
        if (previous != nullptr) {
            palette = previous->palette;
            nextPalette = previous->nextPalette;
            nextPaletteMap = previous->nextPaletteMap;
            palette.normalIteration = palette.zoomedIteration;
            nextPalette.normalIteration = nextPalette.zoomedIteration;
        } else {
            nextPalette = VideoPalette::create(id + 1, normal.map, settings);
            nextPaletteMap = normal.map;
        }

        const bool finished = nextPalette.id == id + 1;
        if (finished) {
            palette = nextPalette;
            palette.distribution.ranks = palette.distribution.ranks.withoutWholeCycles(
                    shader.autoIntervalCycles / shader.calcTotalMultiplier());
        }
        if (previous != nullptr)
            normal.continuePalettes(previous->zoomed, finished);
        else
            normal.paletteRange = normal.computeModular(palette.normalIteration, useModular);
        if (finished && hasZoomed()) {
            const IterationRange &range = normal.paletteRange;
            const double visibleValue = palette.distribution.modular && !range.isEmpty()
                                                ? normal.getChannel(PALETTE_CHANNEL)[range.minIndex]
                                                : AutoInterval::toColoringUnit(shader.iterationColoring, range.logMin);
            generateNextPalette(directory, settings, visibleValue);
        }
        if (finished || previous == nullptr)
            normal.computeNextPalette(nextPalette.normalIteration, useModular);
        if (!hasZoomed())
            return;

        palette.zoomedIteration = changeMap(palette.normalIteration, normal, zoomed);
        nextPalette.zoomedIteration = changeMap(nextPalette.normalIteration, normal, zoomed);
        zoomed.paletteRange = zoomed.computeModular(palette.zoomedIteration, useModular);
        zoomed.computeNextPalette(nextPalette.zoomedIteration, useModular);
    }

    void VideoKeyframe::generateNextPalette(const std::filesystem::path &directory, const Settings &settings,
                                            const double visibleValue) {
        uint32_t distance = std::clamp(settings.video.animation.paletteSmoothing, 1u, id);
        VideoKeyframeMap ahead = {.map = distance > 1 ? readMap(directory, id + 1 - distance) : zoomed.map};
        while (distance > 1 && !isComparable(*normal.map, *ahead.map)) {
            distance /= 2;
            ahead.map = distance > 1 ? readMap(directory, id + 1 - distance) : zoomed.map;
        }

        VideoPalette result = VideoPalette::create(id + 1 - distance, ahead.map, settings);
        const double modularLength = result.normalIteration.getKey().lengths[PALETTE_CHANNEL];
        // (value of the current palette) - (value of the next palette)
        const double offset = IterationRange::toLimitedDouble(
                changeMap(palette.normalIteration, normal, ahead).calcBaseOffset(result.normalIteration));
        result.distribution.ranks = result.distribution.ranks.continued(palette.distribution.ranks.shifted(-offset),
                                                                        visibleValue - offset);
        AutoInterval reference = palette.interval;
        if (reference.isModularAvailable())
            reference.modularStart = std::fmod(reference.modularStart - offset, modularLength);
        result.interval =
                result.interval.aligned(settings.shader.palette.iterationColoring, reference, modularLength);
        result.normalIteration = changeMap(result.normalIteration, ahead, normal);
        nextPalette = std::move(result);
        nextPaletteMap = ahead.map;
    }

    void VideoKeyframe::continueIntervals(const AutoIntervalSources &sources, const ModularLengths &modularLengths,
                                          const VideoKeyframe *previous) {
        for (size_t i = 0; i < MODULAR_CHANNELS; ++i) {
            if (previous != nullptr)
                normal.intervals[i].phase = std::fmod(previous->zoomed.intervals[i].phase, sources[i].period);
            zoomed.intervals[i] =
                    zoomed.intervals[i].aligned(sources[i].iterationColoring, normal.intervals[i], modularLengths[i]);
        }
    }

    void VideoKeyframe::generateGradients(const VideoKeyframe *previous) {
        constexpr auto SLOPE_CHANNEL = static_cast<size_t>(ModularChannel::SLOPE);
        normal.modular[SLOPE_CHANNEL] = previous != nullptr
                                                ? previous->zoomed.modular[SLOPE_CHANNEL]
                                                : std::make_shared<const std::vector<double>>(generateGradient(normal));
        zoomed.modular[SLOPE_CHANNEL] = std::make_shared<const std::vector<double>>(
                hasZoomed() ? generateGradient(zoomed)
                            : std::vector(normal.map->logIterations.size(), IterationGradient::NOT_COMPUTED));
    }

    void VideoKeyframe::generatePaletteLayers(const PaletteLayerKey &key, const VideoKeyframe *previous) {
        normal.modular[PALETTE_CHANNEL] =
                previous != nullptr ? previous->zoomed.modular[PALETTE_CHANNEL] : createPaletteLayers(key, normal);
        if (hasZoomed())
            zoomed.modular[PALETTE_CHANNEL] = createPaletteLayers(key, zoomed);
        // the values do not depend on the base, so all palettes have the same values
        for (VideoKeyframeMap *target: {&normal, &zoomed}) {
            target->modular[NEXT_PALETTE_CHANNEL] = target->modular[PALETTE_CHANNEL];
        }
    }

    std::shared_ptr<const std::vector<double>> VideoKeyframe::createPaletteLayers(const PaletteLayerKey &key,
                                                                                  const VideoKeyframeMap &target) {
        constexpr auto SLOPE_CHANNEL = static_cast<size_t>(ModularChannel::SLOPE);
        const IterationMapView view = target.createView();
        const PaletteLayerIteration iteration(key, target.map->periodMat);
        const auto result = std::make_shared<std::vector<double>>(
                ParallelRange::createArray<double>(view.logIterations.size()));
        if (iteration.isAvailable())
            iteration.computeColumns(*result, target.getChannel(SLOPE_CHANNEL), view, 0, view.width);
        else
            std::ranges::fill(*result, PaletteLayerIteration::NOT_COMPUTED);
        return result;
    }

    std::vector<double> VideoKeyframe::generateGradient(const VideoKeyframeMap &target) {
        const IterationMapView view = target.createView();
        auto result = ParallelRange::createArray<double>(view.logIterations.size());
        IterationGradient(target.map->periodMat, view).computeColumns(result, 0, view.width);
        return result;
    }

    bool VideoKeyframe::isComparable(const RFFDynamicMapBinary &a, const RFFDynamicMapBinary &b) {
        constexpr double MIN_SHARED_PIXELS = 1024;
        if (a.logIterations.size() != b.logIterations.size())
            return false;
        // the period matrix is not used if the map has only the log-iterations
        if (!a.hasRawIterations() || !b.hasRawIterations() || a.periodMat.isCompatible(b.periodMat))
            return true;
        const double zoomIncrement = std::pow(10.0, std::abs(a.logZoom - b.logZoom));
        return static_cast<double>(a.logIterations.size()) >= MIN_SHARED_PIXELS * zoomIncrement * zoomIncrement;
    }

    ModularIteration VideoKeyframe::changeMap(const ModularIteration &iteration, const VideoKeyframeMap &from,
                                              const VideoKeyframeMap &to) {
        const HNREPeriodMat &source = iteration.getPeriodMat();
        const HNREPeriodMat &target = to.map->periodMat;
        // the period matrix is not used if the map has only the log-iterations
        if (!to.map->hasRawIterations() || (source.isCompatible(target) && source.levels() == target.levels()))
            return iteration;

        ModularIteration result(iteration.getKey(), target);
        IterationBase base = iteration.getBase();
        if (base.isEmpty())
            return result;
        if (source.isCompatible(target)) {
            base.iterations = source.toLevels(base.iterations, target.levels());
            result.setBase(std::move(base));
            return result;
        }

        const IterationMapView fromView = from.createView();
        const IterationMapView toView = to.createView();
        base = IterationBase::from(toView);
        result.setBase(base);
        const std::optional<dex> offset = findBaseOffset(iteration, fromView, result, toView,
                                                         std::pow(10.0, to.map->logZoom - from.map->logZoom));
        base.offset = offset.value_or(result.getBaseIteration() - iteration.getBaseIteration());
        result.setBase(std::move(base));
        return result;
    }

    std::optional<dex> VideoKeyframe::findBaseOffset(const ModularIteration &iterationA, const IterationMapView &a,
                                                     const ModularIteration &iterationB, const IterationMapView &b,
                                                     const double zoomIncrement) {
        constexpr double MAX_SAMPLES = 65536;
        constexpr double MAX_EXACT_INTEGER = 9007199254740992; // 2^53

        const double centerX = static_cast<double>(a.width) / 2;
        const double centerY = static_cast<double>(a.height) / 2;
        const double sharedPixels =
                static_cast<double>(a.logIterations.size()) / std::max(1.0, zoomIncrement * zoomIncrement);
        const auto step = static_cast<uint32_t>(std::max(1.0, std::ceil(std::sqrt(sharedPixels / MAX_SAMPLES))));

        std::vector<dex> offsets;
        for (uint32_t y = 0; y < a.height; y += step) {
            for (uint32_t x = 0; x < a.width; x += step) {
                const double targetX = std::round((x - centerX) * zoomIncrement + centerX);
                const double targetY = std::round((y - centerY) * zoomIncrement + centerY);
                if (targetX < 0 || targetX >= b.width || targetY < 0 || targetY >= b.height)
                    continue;
                const auto differenceA = iterationA.calcDifference(a, a.getIndex(x, y));
                const auto differenceB = iterationB.calcDifference(
                        b, b.getIndex(static_cast<uint32_t>(targetX), static_cast<uint32_t>(targetY)));
                if (differenceA && differenceB)
                    offsets.push_back(*differenceA - *differenceB);
            }
        }
        if (offsets.empty())
            return std::nullopt;

        // the shared points are not exactly the same, and some of them are too sensitive to be compared
        const auto median = offsets.begin() + static_cast<std::ptrdiff_t>(offsets.size() / 2);
        std::ranges::nth_element(offsets, median);
        return rff_math::abs(*median) < dex(MAX_EXACT_INTEGER) ? dex(std::round(static_cast<double>(*median)))
                                                               : *median;
    }
} // namespace merutilm::rff2
