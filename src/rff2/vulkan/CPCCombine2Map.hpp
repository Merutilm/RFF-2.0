//
// Created by Merutilm on 2025-09-06.
// Modified by Claude Opus 5.6 on 2026-12-22.
//

#pragma once
#include <array>
#include <vector>
#include <vulkan-helper/engine/configurator/ComputePipelineConfigurator.hpp>
#include "../calc/exponent.hpp"
namespace merutilm::rff2 {
    struct CPCCombine2Map final : vkh::ComputePipelineConfigurator {

        static constexpr uint32_t SET_I2MAP = 0;
        static constexpr uint32_t BINDING_I2MAP_SSBO_NORMAL = 0;
        static constexpr uint32_t TARGET_I2MAP_SSBO_NORMAL_LOG_ITERATION = 0;
        static constexpr uint32_t BINDING_I2MAP_SSBO_ZOOMED = 1;
        static constexpr uint32_t TARGET_I2MAP_SSBO_ZOOMED_LOG_ITERATION = 0;
        static constexpr uint32_t BINDING_I2MAP_SSBO_NORMAL_MODULAR = 2;
        static constexpr uint32_t BINDING_I2MAP_SSBO_ZOOMED_MODULAR = 3;
        static constexpr uint32_t SET_VIDEO = 1;
        static constexpr uint32_t SET_PALETTE = 2;
        static constexpr uint32_t SET_TIME = 3;
        static constexpr uint32_t SET_OUTPUT_IMAGE = 4;
        static constexpr uint32_t BINDING_OUTPUT_MERGED_IMAGE = 0;
        static constexpr uint32_t SET_OUTPUT_ITERATION = 5;
        static constexpr uint32_t SET_STRIPE = 6;

        // host-visible, empty if the modular iteration is not used
        std::array<vkh::BufferContext, 2> modularBuffers = {};

        explicit CPCCombine2Map(vkh::Engine &engine, vkh::WindowContext &wc)
            : ComputePipelineConfigurator(engine, wc, "vk_combine_2map.comp") {
        }

        ~CPCCombine2Map() override { destroyModularBuffers(); }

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

        void setAllLogIterations(const std::vector<double> &normal, const std::vector<double> &zoomed) const;

        /** The channels are placed consecutively. */
        void setAllModularIterations(const std::vector<double> &normal, const std::vector<double> &zoomed) const;

        void set2MapSize(const VkExtent2D &extent, bool useModular);

    protected:
        void configurePushConstant(vkh::PipelineLayoutManager &pipelineLayoutManager) override;

        void configureDescriptors(std::vector<vkh::Descriptor *> &descriptors) override;

    private:
        void destroyModularBuffers();
    };
}
