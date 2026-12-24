//
// Created by Merutilm on 2025-09-06.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <array>
#include <span>
#include <vector>
#include <vulkan-helper/engine/configurator/ComputePipelineConfigurator.hpp>
#include "../algorithm/ModularIteration.hpp"
namespace merutilm::rff2 {
    struct CPCCombine2Map final : vkh::ComputePipelineConfigurator {

        static constexpr uint32_t SET_I2MAP = 0;
        static constexpr uint32_t BINDING_I2MAP_SSBO_NORMAL = 0;
        static constexpr uint32_t BINDING_I2MAP_SSBO_ZOOMED = 1;
        static constexpr uint32_t BINDING_I2MAP_SSBO_NORMAL_MODULAR = 2;
        static constexpr uint32_t BINDING_I2MAP_SSBO_ZOOMED_MODULAR = 3;
        static constexpr uint32_t SET_VIDEO = 1;
        static constexpr uint32_t SET_PALETTE = 2;
        static constexpr uint32_t SET_TIME = 3;
        static constexpr uint32_t SET_OUTPUT_IMAGE = 4;
        static constexpr uint32_t BINDING_OUTPUT_MERGED_IMAGE = 0;
        static constexpr uint32_t SET_OUTPUT_ITERATION = 5;
        static constexpr uint32_t SET_STRIPE = 6;

        // device-local because it is read at every frame. The index is the binding of SET_I2MAP
        std::array<vkh::BufferContext, BINDING_I2MAP_SSBO_ZOOMED_MODULAR + 1> mapBuffers = {};
        vkh::BufferContext stagingBuffer = {}; // host-visible, a value per pixel

        explicit CPCCombine2Map(vkh::Engine &engine, vkh::WindowContext &wc)
            : ComputePipelineConfigurator(engine, wc, "vk_combine_2map.comp") {
        }

        ~CPCCombine2Map() override { destroyMapBuffers(); }

        CPCCombine2Map(const CPCCombine2Map &) = delete;

        CPCCombine2Map &operator=(const CPCCombine2Map &) = delete;

        CPCCombine2Map(CPCCombine2Map &&) = delete;

        CPCCombine2Map &operator=(CPCCombine2Map &&) = delete;

        void updateQueue(vkh::DescriptorUpdateQueue &queue, uint32_t frameIndex) override;

        [[nodiscard]] const vkh::ImageContext &getOutputColorImage() const {
            return getDescriptor(SET_OUTPUT_IMAGE).get<vkh::StorageImage>(0, BINDING_OUTPUT_MERGED_IMAGE).getImageContext();
        }

        void pipelineInitialized() override;

        void renderContextRefreshed() override;

        /** @param values all of them are considered as zero if it is empty */
        void setLogIterations(bool zoomed, std::span<const double> values) const;

        /** @param values all of them are considered as zero if it is empty */
        void setModularIterations(bool zoomed, size_t channel, std::span<const double> values) const;

        /**
         * The uploaded zoomed map becomes the normal map by swapping the buffers, so it is not uploaded again. The zoomed
         * map must be set after this. The GPU must not be using the buffers.
         */
        void moveZoomedToNormal();

        /** @param modularChannels the number of the channels, 0 if the modular iteration is not used */
        void set2MapSize(const VkExtent2D &extent, size_t modularChannels);

    protected:
        void configurePushConstant(vkh::PipelineLayoutManager &pipelineLayoutManager) override;

        void configureDescriptors(std::vector<vkh::Descriptor *> &descriptors) override;

    private:
        void updateMapDescriptors();

        /** Copies a value per pixel to the device-local buffer, and waits until it is finished. */
        void upload(std::span<const double> values, const vkh::BufferContext &dst, size_t dstIndex) const;

        void destroyMapBuffers();
    };
}
