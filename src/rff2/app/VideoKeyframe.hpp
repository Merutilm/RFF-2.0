//
// Created by Claude Opus 5.6 on 2026-12-23.
// Modified by Claude Opus 5.6 on 2026-12-26.
//

#pragma once
#include <array>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "../algorithm/IterationDistribution.hpp"
#include "../calc/exponent.hpp"
#include "../io/RFFDynamicMapBinary.hpp"
#include "../settings/Settings.h"

namespace merutilm::rff2 {
    /** The map of the keyframe, and the values generated from it. */
    struct VideoKeyframeMap {
        std::shared_ptr<const RFFDynamicMapBinary> map; // no data if the id is 0
        // The values of each channel, null if the channel is inactive. They are not changed after they are generated, so the
        // same array is shared with the next keyframe.
        std::array<std::shared_ptr<const std::vector<double>>, VIDEO_MODULAR_CHANNELS> modular;
        IterationRange range; // of the stripe and the slope
        IterationRange paletteRange;
        IterationRange nextPaletteRange;
        AutoIntervals intervals;

        /** The original map must be alive while using this. */
        [[nodiscard]] IterationMapView createView() const;

        /** The values of the channel, or empty if the channel is inactive. */
        [[nodiscard]] std::span<const double> getChannel(size_t channel) const;

        /**
         * Computes the active channels, except for the slope.
         * @param paletteChannel the channel to store the values of the palette
         */
        IterationRange computeModular(const ModularIteration &modularIteration,
                                      size_t paletteChannel = static_cast<size_t>(ModularChannel::PALETTE));

        /** Same as computeModular() for the next palette, but the values of the palette are shared if they are the same. */
        void computeNextPalette(const ModularIteration &modularIteration);

        /**
         * Shares the values of the palettes with the same map of the previous keyframe.
         * @param finished whether the next palette of the previous keyframe is the current palette
         */
        void continuePalettes(const VideoKeyframeMap &previous, bool finished);

        /** Shares the values of the stripe with the same map of the previous keyframe. */
        void continueStripe(const VideoKeyframeMap &previous);

        /**
         * @param wholeRange the result of computeModular()
         * @param trimmedRange see PaletteDistribution::range
         */
        void generateIntervals(const ShaderSettings &shader, const ModularIterationKey &key,
                               const IterationRange &wholeRange, const IterationRange &trimmedRange);
    };

    /**
     * Determines the color of the iteration. It has its own base and the base is not moved to the other pixel, so the
     * same iteration always has exactly the same color even if the map is changed.
     */
    struct VideoPalette {
        uint32_t id = 0; // the map which it is generated from
        ModularIteration normalIteration; // for the pixels of the normal map
        ModularIteration zoomedIteration; // for the pixels of the zoomed map, has the same base
        PaletteDistribution distribution;
        AutoInterval interval;

        /** The map must have the same size as the video. */
        [[nodiscard]] static VideoPalette create(uint32_t id, const std::shared_ptr<const RFFDynamicMapBinary> &map,
                                                 const Settings &settings);
    };

    /**
     * Two maps between the integer frames, and the values generated from them. <br/>
     * It does not use the GPU, so it can be created by the background thread.
     */
    struct VideoKeyframe {
        uint32_t id = 0; // integer part of the frame. The zoomed map is id, and the normal map is id + 1
        VideoKeyframeMap normal;
        VideoKeyframeMap zoomed;
        VideoPalette palette;
        VideoPalette nextPalette; // the color is changed to this until the frame of its map
        std::shared_ptr<const RFFDynamicMapBinary> nextPaletteMap; // it becomes the zoomed map later, so not read again

        /**
         * @param previous the keyframe rendered before this one, or null. Its zoomed map and the values are reused if
         * possible
         */
        [[nodiscard]] static VideoKeyframe create(const std::filesystem::path &directory, uint32_t id,
                                                  const Settings &settings, const VideoKeyframe *previous);

        [[nodiscard]] bool hasZoomed() const {
            return zoomed.map->logIterations.size() == normal.map->logIterations.size();
        }

        [[nodiscard]] double getLogMaxIteration() const;

        /** 0 if the color is determined by palette, and 1 if it is determined by nextPalette. */
        [[nodiscard]] double getPaletteRatio(double frame) const;

        /** Releases the values of the normal map. The next keyframe uses the values of the zoomed map. */
        void releaseModular();

    private:
        /** @param mapID the default map is returned if it is 0 */
        [[nodiscard]] static std::shared_ptr<const RFFDynamicMapBinary> readMap(const std::filesystem::path &directory,
                                                                                uint32_t mapID);

        /** Generates the stripe and the slope from the shared base. */
        void generateIntervals(const Settings &settings, const VideoKeyframe *previous);

        /** The slope of the modular values is replaced by the gradient, because it does not depend on the shader. */
        void generateGradients(const VideoKeyframe *previous);

        /** Generates the palettes whose periods are picked for each pixel. The gradients must be generated before this. */
        void generatePaletteLayers(const PaletteLayerKey &key, const VideoKeyframe *previous);

        [[nodiscard]] static std::shared_ptr<const std::vector<double>>
        createPaletteLayers(const PaletteLayerKey &key, const VideoKeyframeMap &target);

        /**
         * Continues the palettes of the previous keyframe. If the normal map is the map of its next palette, the next
         * palette is generated from the map ahead.
         */
        void generatePalettes(const std::filesystem::path &directory, const Settings &settings,
                              const VideoKeyframe *previous);

        /**
         * Generates the palette from the map ahead. Its minimum iteration has the same color as the current palette.
         * The nearer map is used if the iterations are not comparable.
         * @param visibleValue the minimum value of the normal map, generated by the current palette
         */
        void generateNextPalette(const std::filesystem::path &directory, const Settings &settings, double visibleValue);

        /**
         * Continues from the previous keyframe, so the brightness of the same point is changed slowly.
         * The minimum iteration of the zoomed map has the same phase in the both maps. The palette does not use it.
         */
        void continueIntervals(const AutoIntervalSources &sources, const ModularLengths &modularLengths,
                               const VideoKeyframe *previous);

        [[nodiscard]] static std::vector<double> generateGradient(const VideoKeyframeMap &target);

        /** Whether changeMap() is precise enough. */
        [[nodiscard]] static bool isComparable(const RFFDynamicMapBinary &a, const RFFDynamicMapBinary &b);

        /**
         * Generates the same values from the other map. The result is exactly the same as the original if the period
         * matrices are compatible.
         * @param iteration it is available for the pixels of the map from
         */
        [[nodiscard]] static ModularIteration changeMap(const ModularIteration &iteration, const VideoKeyframeMap &from,
                                                        const VideoKeyframeMap &to);

        /**
         * Finds the iteration of the base of b - the iteration of the base of a, using the points shared by two maps.
         * It is required if the period matrices are not compatible.
         * @param zoomIncrement how much b is magnified from a
         * @return empty if there are no shared points
         */
        [[nodiscard]] static std::optional<dex> findBaseOffset(const ModularIteration &iterationA,
                                                               const IterationMapView &a,
                                                               const ModularIteration &iterationB,
                                                               const IterationMapView &b, double zoomIncrement);
    };
} // namespace merutilm::rff2
