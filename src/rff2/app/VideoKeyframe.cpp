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
    IterationMapView VideoKeyframeMap::createView() const {
        return {.width = map->width,
                .height = map->height,
                .logIterations = map->logIterations,
                .iterations = map->iterations,
                .levels = map->hasRawIterations() ? map->periodMat.levels() : 0,
                .decIterations = map->decIterations,
                .logMaxIteration = map->logMaxIteration};
    }

    void VideoKeyframeMap::generate(const ShaderSettings &shader, const ModularIteration &modularIteration,
                                    const bool useModular) {
        const IterationMapView view = createView();
        const size_t len = view.logIterations.size();
        const auto getChannel = [this, len](const size_t channel) {
            return std::span(modular).subspan(channel * len, len);
        };

        IterationRange range;
        if (useModular) {
            modular = ParallelRange::createArray<double>(len * MODULAR_CHANNELS);
            std::array<std::span<double>, MODULAR_CHANNELS> out;
            for (size_t i = 0; i < MODULAR_CHANNELS; ++i) {
                out[i] = getChannel(i);
            }
            range = modularIteration.computeAll(out, view);
        } else {
            range = IterationRange::from(view.logIterations, view.logMaxIteration);
        }

        distribution = PaletteDistribution::from(PaletteDistributionSource::from(shader.palette), modularIteration, view,
                                                 std::span<const double>(modular).first(useModular ? len : 0));
        intervals = AutoIntervalRanges::from(modularIteration.getKey(), range, distribution.range,
                                             [&getChannel](const size_t channel, const size_t index) {
                                                 return getChannel(channel)[index];
                                             })
                            .createIntervals(AutoIntervalSource::from(shader));
    }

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
        result.normal.map = previous != nullptr ? previous->zoomed.map : read(id + 1);
        result.zoomed.map = read(id);
        result.generate(settings, previous);
        return result;
    }

    double VideoKeyframe::getLogMaxIteration() const {
        return id == 0 ? normal.map->logMaxIteration
                       : std::min(normal.map->logMaxIteration, zoomed.map->logMaxIteration);
    }

    void VideoKeyframe::releaseModular() {
        normal.modular = {};
        zoomed.modular = {};
    }

    void VideoKeyframe::generate(const Settings &settings, const VideoKeyframe *previous) {
        const ShaderSettings &shader = settings.shader;
        const bool useModular = settings.fractal.perturbation.modularIteration;
        // all channels are inactive if the modular iteration is not used
        const auto key = useModular ? ModularIterationKey::from(shader) : ModularIterationKey{};
        ModularIteration normalIteration(key, normal.map->periodMat);
        ModularIteration zoomedIteration(key, zoomed.map->periodMat);
        const bool comparable = shareBase(normalIteration, zoomedIteration,
                                          PaletteDistributionSource::from(shader.palette).isRequired());

        normal.generate(shader, normalIteration, useModular);
        if (hasZoomed())
            zoomed.generate(shader, zoomedIteration, useModular);
        else
            zoomed.modular = ParallelRange::createArray<double>(normal.modular.size());

        zoomed.distribution.ranks = zoomed.distribution.ranks.shifted(-zoomedOffset);
        continueDistributions(comparable, settings.video.animation.paletteSmoothing, shader.palette.autoIntervalCycles,
                              previous);
        continueIntervals(AutoIntervalSource::from(shader), key.lengths, previous);
        if (key.isActive(static_cast<size_t>(ModularChannel::SLOPE)))
            generateGradients(previous);
    }

    bool VideoKeyframe::shareBase(ModularIteration &normalIteration, ModularIteration &zoomedIteration,
                                  const bool refined) {
        if (!normalIteration.getKey().usesDifference())
            return hasZoomed();

        const IterationMapView normalView = normal.createView();
        const IterationMapView zoomedView = zoomed.createView();
        IterationBase normalBase = IterationBase::from(normalView);
        IterationBase zoomedBase = IterationBase::from(zoomedView);
        // both maps must have the base, or none of them
        if (normalBase.isEmpty() || (hasZoomed() && zoomedBase.isEmpty()))
            return hasZoomed();

        const auto setBase = [refined](ModularIteration &iteration, const IterationMapView &view, IterationBase base) {
            iteration.setBase(std::move(base));
            if (refined)
                PaletteDistribution::refineBase(iteration, view);
        };
        setBase(normalIteration, normalView, std::move(normalBase));
        if (!hasZoomed())
            return false;
        setBase(zoomedIteration, zoomedView, std::move(zoomedBase));

        const HNREPeriodMat &periodMat = normal.map->periodMat;
        if (periodMat.getRaw() == zoomed.map->periodMat.getRaw()) {
            zoomedOffset = IterationRange::toLimitedDouble(periodMat.calcDifference<dex>(
                    zoomedIteration.getBase().iterations, normalIteration.getBase().iterations));
            // the same iteration of two maps must be rounded to the same value, so the same base is used
            zoomedIteration.setBase(normalIteration.getBase());
            return true;
        }

        const std::optional<dex> offset =
                findBaseOffset(normalIteration, normalView, zoomedIteration, zoomedView,
                               std::pow(10.0, zoomed.map->logZoom - normal.map->logZoom));
        IterationBase shared = zoomedIteration.getBase();
        shared.offset = offset.value_or(zoomedIteration.getBaseIteration() - normalIteration.getBaseIteration());
        zoomedOffset = IterationRange::toLimitedDouble(shared.offset);
        zoomedIteration.setBase(std::move(shared));
        return offset.has_value();
    }

    void VideoKeyframe::continueDistributions(const bool comparable, const uint32_t smoothing, const double cycles,
                                              const VideoKeyframe *previous) {
        PaletteDistribution &current = normal.distribution;
        if (previous != nullptr) {
            const PaletteDistribution &last = previous->zoomed.distribution;
            if (!last.ranks.isEmpty() && last.modular == current.modular && last.difference == current.difference)
                current.ranks = last.ranks.withoutWholeCycles(cycles);
        }
        if (comparable) {
            IterationDistribution &ranks = zoomed.distribution.ranks;
            const IterationDistribution reference = current.ranks.shifted(-zoomedOffset);
            ranks = IterationDistribution::blend(reference, ranks.aligned(reference), 1.0 / std::max(1u, smoothing));
        }
    }

    void VideoKeyframe::continueIntervals(const AutoIntervalSources &sources, const ModularLengths &modularLengths,
                                          const VideoKeyframe *previous) {
        for (size_t i = 0; i < MODULAR_CHANNELS; ++i) {
            if (previous != nullptr)
                normal.intervals[i].phase = std::fmod(previous->zoomed.intervals[i].phase, 1);
            zoomed.intervals[i] =
                    zoomed.intervals[i].aligned(sources[i].iterationColoring, normal.intervals[i], modularLengths[i]);
        }
    }

    void VideoKeyframe::generateGradients(const VideoKeyframe *previous) {
        const size_t len = normal.map->logIterations.size();
        const auto begin = static_cast<std::ptrdiff_t>(static_cast<size_t>(ModularChannel::SLOPE) * len);
        const bool reused = previous != nullptr && previous->zoomedGradient.size() == len;
        zoomedGradient = hasZoomed() ? generateGradient(zoomed) : std::vector(len, IterationGradient::NOT_COMPUTED);
        std::ranges::copy(reused ? previous->zoomedGradient : generateGradient(normal), normal.modular.begin() + begin);
        std::ranges::copy(zoomedGradient, zoomed.modular.begin() + begin);
    }

    std::vector<double> VideoKeyframe::generateGradient(const VideoKeyframeMap &target) {
        const IterationMapView view = target.createView();
        std::vector<double> result(view.logIterations.size());
        IterationGradient(target.map->periodMat, view).computeColumns(result, 0, view.width);
        return result;
    }

    std::optional<dex> VideoKeyframe::findBaseOffset(const ModularIteration &normalIteration,
                                                     const IterationMapView &normal,
                                                     const ModularIteration &zoomedIteration,
                                                     const IterationMapView &zoomed, const double zoomIncrement) {
        constexpr double MAX_SAMPLES = 65536;
        constexpr double MAX_EXACT_INTEGER = 9007199254740992; // 2^53

        const double centerX = static_cast<double>(normal.width) / 2;
        const double centerY = static_cast<double>(normal.height) / 2;
        const double sharedPixels = static_cast<double>(normal.logIterations.size()) / (zoomIncrement * zoomIncrement);
        const auto step = static_cast<uint32_t>(std::max(1.0, std::ceil(std::sqrt(sharedPixels / MAX_SAMPLES))));

        std::vector<dex> offsets;
        for (uint32_t y = 0; y < normal.height; y += step) {
            for (uint32_t x = 0; x < normal.width; x += step) {
                const double zoomedX = std::round((x - centerX) * zoomIncrement + centerX);
                const double zoomedY = std::round((y - centerY) * zoomIncrement + centerY);
                if (zoomedX < 0 || zoomedX >= zoomed.width || zoomedY < 0 || zoomedY >= zoomed.height)
                    continue;
                const auto normalDifference = normalIteration.calcDifference(normal, normal.getIndex(x, y));
                const auto zoomedDifference = zoomedIteration.calcDifference(
                        zoomed,
                        zoomed.getIndex(static_cast<uint32_t>(zoomedX), static_cast<uint32_t>(zoomedY)));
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
