//
// Created by Merutilm on 2025-09-10.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include "opencv2/core/mat.hpp"
#include "vulkan-helper/engine/configurator/ComputePipelineConfigurator.hpp"

namespace merutilm::rff2{
    struct CPCImageRGBA2BGRA final : public vkh::ComputePipelineConfigurator {
        static constexpr uint32_t SET_INFO = 0;
        static constexpr uint32_t BINDING_PREV_IMAGE_SAMPLER = 0;
        static constexpr uint32_t BINDING_OUTPUT_SSBO = 1;
        static constexpr uint32_t BINDING_TEXT_MASK_SSBO = 2;

        vkh::BufferContext outputBuffer = {}; // device-local, shared with the other API if it is supported
        vkh::BufferContext textMaskBuffer = {}; // host-visible, the extent and the opacities

        explicit CPCImageRGBA2BGRA(vkh::Engine &engine, vkh::WindowContext &wc) : ComputePipelineConfigurator(
            engine, wc, "vk_image_rgba2bgra.comp") {
        }

        ~CPCImageRGBA2BGRA() override;

        CPCImageRGBA2BGRA(const CPCImageRGBA2BGRA &) = delete;

        CPCImageRGBA2BGRA &operator=(const CPCImageRGBA2BGRA &) = delete;

        CPCImageRGBA2BGRA(CPCImageRGBA2BGRA &&) = delete;

        CPCImageRGBA2BGRA &operator=(CPCImageRGBA2BGRA &&) = delete;

        void updateQueue(vkh::DescriptorUpdateQueue &queue, uint32_t frameIndex) override;

        void pipelineInitialized() override;

        void renderContextRefreshed() override;

        /**
         * Draws the text on the left-top of the image. The previous frame must be finished.
         * @param mask CV_8UC4, the opacity of the shadow and the opacity of the text. empty to hide the text
         */
        void setTextMask(const cv::Mat &mask);

        /** The frames in flight share it, so the next frame must be rendered after the buffer is used. */
        [[nodiscard]] const vkh::BufferContext &getOutputBuffer() const { return outputBuffer; }

    protected:
        void configurePushConstant(vkh::PipelineLayoutManager & pipelineLayoutManager) override;

        void configureDescriptors(std::vector<vkh::Descriptor *> &descriptors) override;

    private:
        void reloadBuffer(vkh::BufferContext &context, const vkh::BufferInitInfo &info, uint32_t binding);

        void destroyBuffer(vkh::BufferContext &context) const;
    };

}