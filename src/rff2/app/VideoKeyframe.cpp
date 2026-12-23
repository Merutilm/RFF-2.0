//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#include "VideoKeyframe.hpp"

#include <algorithm>
#include <cmath>
#include <span>

#include "../algorithm/IterationGradient.hpp"
#include "../parallel/ParallelRange.hpp"

namespace merutilm::rff2 {
    VideoKeyframe VideoKeyframe::create(const std::filesystem::path &directory, const uint32_t id,
                                        const Settings &settings, const VideoKeyframe *previous) {
        const auto read = [&directory](const uint32_t mapID) {
            // DEFAULT is const, so the conditional operator copies the map instead of moving it
            if (mapID == 0)
                return std::make_shared<const RFFDynamicMapBinary>(RFFDynamicMapBinary::DEFAULT);
            return std::make_shared<const RFFDynamicMapBinary>(RFFDynamicMapBinary::readByID(directory, mapID));
        };
        if (previous != nullptr && previous->id != id + 1)
            previous = nullptr;

        VideoKeyframe result;
        result.id = id;
        result.normalMap = previous != nullptr ? previous->zoomedMap : read(id + 1);
        result.zoomedMap = read(id);
        result.generate(settings, previous);
        return result;
    }

    double VideoKeyframe::getLogMaxIteration() const {
        return id == 0 ? normal().logMaxIteration : std::min(normal().logMaxIteration, zoomed().logMaxIteration);
    }

    void VideoKeyframe::releaseModular() {
        normalModular = {};
        zoomedModular = {};
    }

    void VideoKeyframe::generate(const Settings &settings, const VideoKeyframe *previous) {
        const RFFDynamicMapBinary &normal = this->normal();
        const RFFDynamicMapBinary &zoomed = this->zoomed();
        const auto key = ModularIterationKey::from(settings.shader);
        const auto distributionSource = PaletteDistributionSource::from(settings.shader.palette);
        const auto sources = AutoIntervalSource::from(settings.shader);
        const auto createIntervals = [&sources, &key](const IterationRange &wholeRange, const IterationRange &paletteRange,
                                                  const std::vector<double> &modular) {
            const size_t len = modular.size() / MODULAR_CHANNELS;
            AutoIntervals intervals;
            for (size_t i = 0; i < MODULAR_CHANNELS; ++i) {
                const bool trimmed = i == static_cast<size_t>(ModularChannel::PALETTE) && !paletteRange.isEmpty();
                const IterationRange &range = trimmed ? paletteRange : wholeRange;
                const bool available = !modular.empty() && i < REMAINDER_CHANNELS && key.isActive(i);
                intervals[i] = AutoInterval::from(sources[i], range,
                                                  available ? modular[i * len + range.minIndex]
                                                            : AutoInterval::MODULAR_UNAVAILABLE);
            }
            return intervals;
        };

        const uint32_t smoothing = settings.video.animation.paletteSmoothing;
        const double cycles = settings.shader.palette.autoIntervalCycles;
        const size_t len = normal.logIterations.size();
        const bool hasZoomed = this->hasZoomed();
        if (!settings.fractal.perturbation.modularIteration) {
            setDistributions(PaletteDistribution::from(distributionSource, {}, createMapView(normal), {}),
                             hasZoomed ? PaletteDistribution::from(distributionSource, {}, createMapView(zoomed), {})
                                       : PaletteDistribution(),
                             hasZoomed ? std::optional(0.0) : std::nullopt, smoothing, cycles, previous);
            setIntervals(createIntervals(IterationRange::from(normal.logIterations, normal.logMaxIteration),
                                         normalDistribution.range, {}),
                         createIntervals(IterationRange::from(zoomed.logIterations, zoomed.logMaxIteration),
                                         zoomedDistribution.range, {}),
                         sources, key.lengths, previous);
            return;
        }

        bool baseShared = true;
        ModularIteration normalIteration(key, normal.periodMat);
        ModularIteration zoomedIteration(key, zoomed.periodMat);
        if (key.usesDifference()) {
            const auto createBase = [](const RFFDynamicMapBinary &map) {
                return map.hasRawIterations() ? IterationBase::from(map.logIterations, map.iterations,
                                                                    map.periodMat.levels(), map.logMaxIteration)
                                              : IterationBase();
            };
            IterationBase normalBase = createBase(normal);
            IterationBase zoomedBase = createBase(zoomed);
            // both maps must have the base, or none of them
            if (!normalBase.isEmpty() && (!hasZoomed || !zoomedBase.isEmpty())) {
                const auto setBase = [&](ModularIteration &iteration, const RFFDynamicMapBinary &map,
                                         IterationBase base) {
                    iteration.setBase(std::move(base));
                    if (distributionSource.isRequired())
                        PaletteDistribution::refineBase(iteration, createMapView(map));
                };
                setBase(normalIteration, normal, std::move(normalBase));
                if (hasZoomed) {
                    setBase(zoomedIteration, zoomed, std::move(zoomedBase));
                    const std::optional<dex> offset = calcBaseOffset(normalIteration, normal, zoomedIteration, zoomed);
                    IterationBase shared = zoomedIteration.getBase();
                    shared.offset = offset.value_or(zoomedIteration.getBaseIteration() -
                                                    normalIteration.getBaseIteration());
                    zoomedIteration.setBase(std::move(shared));
                    baseShared = offset.has_value();
                }
            }
        }

        IterationRange normalRange;
        IterationRange zoomedRange;
        normalModular = generateModular(normalIteration, normal, len, normalRange);
        zoomedModular = generateModular(zoomedIteration, zoomed, len, zoomedRange);
        const double offset = IterationRange::toLimitedDouble(zoomedIteration.getBase().offset);
        PaletteDistribution zoomedOwn;
        if (hasZoomed) {
            zoomedOwn = PaletteDistribution::from(distributionSource, zoomedIteration, createMapView(zoomed),
                                                  std::span(zoomedModular).first(len));
            zoomedOwn.ranks = zoomedOwn.ranks.shifted(-offset);
        }
        setDistributions(PaletteDistribution::from(distributionSource, normalIteration, createMapView(normal),
                                                   std::span(normalModular).first(len)),
                         std::move(zoomedOwn), hasZoomed && baseShared ? std::optional(offset) : std::nullopt,
                         smoothing, cycles, previous);
        if (hasZoomed)
            zoomedOffset = offset;
        setIntervals(createIntervals(normalRange, normalDistribution.range, normalModular),
                     createIntervals(zoomedRange, zoomedDistribution.range, zoomedModular), sources, key.lengths,
                     previous);
        if (constexpr auto SLOPE = static_cast<size_t>(ModularChannel::SLOPE); key.isActive(SLOPE)) {
            const bool reused = previous != nullptr && previous->zoomedGradient.size() == len;
            zoomedGradient = generateGradient(zoomed, len);
            const auto begin = static_cast<std::ptrdiff_t>(SLOPE * len);
            std::ranges::copy(reused ? previous->zoomedGradient : generateGradient(normal, len),
                              normalModular.begin() + begin);
            std::ranges::copy(zoomedGradient, zoomedModular.begin() + begin);
        }
    }

    void VideoKeyframe::setDistributions(PaletteDistribution normalNew, PaletteDistribution zoomedNew,
                                         const std::optional<double> &offset, const uint32_t smoothing,
                                         const double cycles, const VideoKeyframe *previous) {
        const bool continued = previous != nullptr && !previous->zoomedDistribution.ranks.isEmpty() &&
                               previous->zoomedDistribution.modular == normalNew.modular &&
                               previous->zoomedDistribution.difference == normalNew.difference;
        normalDistribution = std::move(normalNew);
        if (continued)
            normalDistribution.ranks = previous->zoomedDistribution.ranks.withoutWholeCycles(cycles);
        zoomedDistribution = std::move(zoomedNew);
        zoomedOffset = offset.value_or(0);
        if (offset) {
            const IterationDistribution reference = normalDistribution.ranks.shifted(-zoomedOffset);
            zoomedDistribution.ranks =
                    IterationDistribution::blend(reference, zoomedDistribution.ranks.aligned(reference),
                                                 1.0 / std::max(1u, smoothing));
        }
    }

    void VideoKeyframe::setIntervals(const AutoIntervals &normalNew, const AutoIntervals &zoomedNew,
                                     const AutoIntervalSources &sources, const ModularLengths &modularLengths,
                                     const VideoKeyframe *previous) {
        for (size_t i = 0; i < MODULAR_CHANNELS; ++i) {
            normalIntervals[i] = normalNew[i];
            if (previous != nullptr)
                normalIntervals[i].phase = std::fmod(previous->zoomedIntervals[i].phase, 1);
            zoomedIntervals[i] =
                    zoomedNew[i].aligned(sources[i].iterationColoring, normalIntervals[i], modularLengths[i]);
        }
    }

    IterationMapView VideoKeyframe::createMapView(const RFFDynamicMapBinary &map) {
        return {.width = map.width,
                .height = map.height,
                .logIterations = map.logIterations,
                .iterations = map.iterations,
                .levels = map.hasRawIterations() ? map.periodMat.levels() : 0,
                .decIterations = map.decIterations,
                .logMaxIteration = map.logMaxIteration};
    }

    std::vector<double> VideoKeyframe::generateModular(const ModularIteration &modularIteration,
                                                                  const RFFDynamicMapBinary &map, const size_t len,
                                                                  IterationRange &range) {
        auto result = ParallelRange::createArray<double>(len * MODULAR_CHANNELS);
        if (map.logIterations.size() != len)
            return result; // no zoomed map

        std::array<std::span<double>, MODULAR_CHANNELS> out;
        for (size_t i = 0; i < MODULAR_CHANNELS; ++i) {
            out[i] = std::span(result).subspan(i * len, len);
        }
        range = modularIteration.computeAll(out, map.width, map.height, map.logIterations, map.iterations,
                                            map.hasRawIterations() ? map.periodMat.levels() : 0, map.decIterations,
                                            map.logMaxIteration);
        return result;
    }

    std::vector<double> VideoKeyframe::generateGradient(const RFFDynamicMapBinary &map, const size_t len) {
        std::vector<double> result(len, IterationGradient::NOT_COMPUTED);
        if (map.logIterations.size() == len && map.hasRawIterations()) {
            IterationGradient(map.periodMat, static_cast<uint16_t>(map.width), static_cast<uint16_t>(map.height),
                              map.logIterations, map.iterations, map.periodMat.levels(), map.decIterations,
                              map.logMaxIteration)
                    .computeColumns(result, 0, map.width);
        }
        return result;
    }

    std::optional<dex> VideoKeyframe::calcBaseOffset(const ModularIteration &normalModular,
                                                 const RFFDynamicMapBinary &normal,
                                                 const ModularIteration &zoomedModular,
                                                 const RFFDynamicMapBinary &zoomed) {
        const std::vector<itt::ptb> &normalBase = normalModular.getBase().iterations;
        const std::vector<itt::ptb> &zoomedBase = zoomedModular.getBase().iterations;
        if (normal.periodMat.getRaw() == zoomed.periodMat.getRaw() && normalBase.size() == zoomedBase.size())
            return normal.periodMat.calcDifference<dex>(zoomedBase, normalBase);

        constexpr double MAX_SAMPLES = 65536;
        constexpr double MAX_EXACT_INTEGER = 9007199254740992; // 2^53

        const double zoomIncrement = std::pow(10.0, zoomed.logZoom - normal.logZoom);
        const double centerX = static_cast<double>(normal.width) / 2;
        const double centerY = static_cast<double>(normal.height) / 2;
        const double sharedPixels = static_cast<double>(normal.logIterations.size()) / (zoomIncrement * zoomIncrement);
        const auto step = static_cast<uint32_t>(std::max(1.0, std::ceil(std::sqrt(sharedPixels / MAX_SAMPLES))));

        const auto getDifference = [](const ModularIteration &modular, const RFFDynamicMapBinary &map,
                                      const size_t index) -> std::optional<dex> {
            const size_t levels = map.periodMat.levels();
            const auto difference = modular.calcDifference(std::span(map.iterations).subspan(index * levels, levels),
                                                           map.logIterations[index], map.logMaxIteration);
            return difference ? std::optional(*difference + map.decIterations[index]) : std::nullopt;
        };

        std::vector<dex> offsets;
        for (uint32_t y = 0; y < normal.height; y += step) {
            for (uint32_t x = 0; x < normal.width; x += step) {
                const double zoomedX = std::round((x - centerX) * zoomIncrement + centerX);
                const double zoomedY = std::round((y - centerY) * zoomIncrement + centerY);
                if (zoomedX < 0 || zoomedX >= zoomed.width || zoomedY < 0 || zoomedY >= zoomed.height)
                    continue;
                const auto normalDifference =
                        getDifference(normalModular, normal, static_cast<size_t>(y) * normal.width + x);
                const auto zoomedDifference = getDifference(
                        zoomedModular, zoomed, static_cast<size_t>(zoomedY) * zoomed.width + static_cast<size_t>(zoomedX));
                if (normalDifference && zoomedDifference)
                    offsets.push_back(*normalDifference - *zoomedDifference);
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
