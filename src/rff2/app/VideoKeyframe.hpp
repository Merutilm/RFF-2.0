//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <filesystem>
#include <memory>
#include <optional>
#include <vector>

#include "../algorithm/IterationDistribution.hpp"
#include "../calc/exponent.hpp"
#include "../io/RFFDynamicMapBinary.hpp"
#include "../settings/Settings.h"

namespace merutilm::rff2 {
    /** The map of the keyframe, and the values generated from it. */
    struct VideoKeyframeMap {
        std::shared_ptr<const RFFDynamicMapBinary> map; // no data if the id is 0
        std::vector<double> modular; // empty if the modular iteration is not used
        AutoIntervals intervals;
        PaletteDistribution distribution;

        /** The original map must be alive while using this. */
        [[nodiscard]] IterationMapView createView() const;

        /**
         * Generates everything of this struct, except for the slope. The map must have the same size as the video.
         * @param useModular if it is false, all channels of modularIteration must be inactive
         */
        void generate(const ShaderSettings &shader, const ModularIteration &modularIteration, bool useModular);
    };

    /**
     * Two maps between the integer frames, and the values generated from them. <br/>
     * It does not use the GPU, so it can be created by the background thread.
     */
    struct VideoKeyframe {
        uint32_t id = 0; // integer part of the frame. The zoomed map is id, and the normal map is id + 1
        VideoKeyframeMap normal;
        VideoKeyframeMap zoomed; // the values of the distribution are based on its own base, unlike the intervals
        std::vector<double> zoomedGradient; // reused if the zoomed map becomes the normal map
        double zoomedOffset = 0; // iteration of the zoomed base - the iteration of the normal base

        /** @param previous the keyframe rendered before this one, or null. Its zoomed map is reused if possible */
        [[nodiscard]] static VideoKeyframe create(const std::filesystem::path &directory, uint32_t id,
                                                  const Settings &settings, const VideoKeyframe *previous);

        [[nodiscard]] bool hasZoomed() const {
            return zoomed.map->logIterations.size() == normal.map->logIterations.size();
        }

        [[nodiscard]] double getLogMaxIteration() const;

        void releaseModular();

    private:
        /** @param previous the keyframe whose zoomed map is the normal map of this one, or null */
        void generate(const Settings &settings, const VideoKeyframe *previous);

        /**
         * Finds the base pixels, and sets zoomedOffset. The base of the normal map is also used by the zoomed map if it
         * is possible.
         * @param refined whether the base must be moved to the median pixel. See PaletteDistribution::refineBase()
         * @return false if the iterations of two maps cannot be compared
         */
        [[nodiscard]] bool shareBase(ModularIteration &normalIteration, ModularIteration &zoomedIteration,
                                     bool refined);

        /** The slope of the modular values is replaced by the gradient, because it does not depend on the shader. */
        void generateGradients(const VideoKeyframe *previous);

        /**
         * Continues from the previous keyframe, so the color of the same point is changed slowly.
         * The minimum iteration of the zoomed map has the same color in the both maps.
         * @param comparable the result of shareBase()
         * @param cycles how many times the palette is repeated while the rank is increased by 1
         */
        void continueDistributions(bool comparable, uint32_t smoothing, double cycles, const VideoKeyframe *previous);

        /** Same as continueDistributions(), but for the intervals. */
        void continueIntervals(const AutoIntervalSources &sources, const ModularLengths &modularLengths,
                               const VideoKeyframe *previous);

        [[nodiscard]] static std::vector<double> generateGradient(const VideoKeyframeMap &target);

        /**
         * Finds the iteration of the zoomed base - the iteration of the normal base, using the points shared by two maps.
         * It is required if the period matrices are different.
         * @return empty if there are no shared points
         */
        [[nodiscard]] static std::optional<dex> findBaseOffset(const ModularIteration &normalIteration,
                                                               const IterationMapView &normal,
                                                               const ModularIteration &zoomedIteration,
                                                               const IterationMapView &zoomed, double zoomIncrement);
    };
} // namespace merutilm::rff2
