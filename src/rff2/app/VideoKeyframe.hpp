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
    /**
     * Two maps between the integer frames, and the values generated from them. <br/>
     * It does not use the GPU, so it can be created by the background thread.
     */
    struct VideoKeyframe {
        uint32_t id = 0; // integer part of the frame. The zoomed map is id, and the normal map is id + 1
        std::shared_ptr<const RFFDynamicMapBinary> normalMap;
        std::shared_ptr<const RFFDynamicMapBinary> zoomedMap; // no data if id is 0
        std::vector<double> normalModular; // empty if the modular iteration is not used
        std::vector<double> zoomedModular;
        std::vector<double> zoomedGradient; // reused if the zoomed map becomes the normal map
        AutoIntervals normalIntervals;
        AutoIntervals zoomedIntervals;
        PaletteDistribution normalDistribution;
        PaletteDistribution zoomedDistribution; // the values are based on its own base, unlike the intervals
        double zoomedOffset = 0; // iteration of the zoomed base - the iteration of the normal base

        /** @param previous the keyframe rendered before this one, or null. Its zoomed map is reused if possible */
        [[nodiscard]] static VideoKeyframe create(const std::filesystem::path &directory, uint32_t id,
                                                  const Settings &settings, const VideoKeyframe *previous);

        [[nodiscard]] const RFFDynamicMapBinary &normal() const { return *normalMap; }

        [[nodiscard]] const RFFDynamicMapBinary &zoomed() const { return *zoomedMap; }

        [[nodiscard]] bool hasZoomed() const {
            return zoomed().logIterations.size() == normal().logIterations.size();
        }

        [[nodiscard]] double getLogMaxIteration() const;

        void releaseModular();

    private:
        /** @param previous the keyframe whose zoomed map is the normal map of this one, or null */
        void generate(const Settings &settings, const VideoKeyframe *previous);

        /**
         * Continues from the previous keyframe, so the color of the same point is changed slowly.
         * The minimum iteration of the zoomed map has the same color in the both maps.
         * @param cycles how many times the palette is repeated while the rank is increased by 1
         */
        void setDistributions(PaletteDistribution normalNew, PaletteDistribution zoomedNew,
                              const std::optional<double> &offset, uint32_t smoothing, double cycles,
                              const VideoKeyframe *previous);

        /** Same as setDistributions(), but for the intervals. */
        void setIntervals(const AutoIntervals &normalNew, const AutoIntervals &zoomedNew,
                          const AutoIntervalSources &sources, const ModularLengths &modularLengths,
                          const VideoKeyframe *previous);

        /** The slope is not generated, because it does not depend on the shader. See generateGradient() */
        [[nodiscard]] static std::vector<double> generateModular(const ModularIteration &modularIteration,
                                                                 const RFFDynamicMapBinary &map, size_t len,
                                                                 IterationRange &range);

        [[nodiscard]] static IterationMapView createMapView(const RFFDynamicMapBinary &map);

        [[nodiscard]] static std::vector<double> generateGradient(const RFFDynamicMapBinary &map, size_t len);

        /**
         * Finds the iteration of the zoomed base - the iteration of the normal base. It is exact if the period matrices
         * are the same, or the points shared by two maps are used.
         * @return empty if there are no shared points
         */
        [[nodiscard]] static std::optional<dex> calcBaseOffset(const ModularIteration &normalModular,
                                                               const RFFDynamicMapBinary &normal,
                                                               const ModularIteration &zoomedModular,
                                                               const RFFDynamicMapBinary &zoomed);
    };
} // namespace merutilm::rff2
