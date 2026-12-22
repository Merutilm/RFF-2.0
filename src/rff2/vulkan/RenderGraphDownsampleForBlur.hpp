//
// Created by Merutilm on 2025-08-29.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include "GPCDownsampleForBlur.hpp"
#include "SharedImageContextIndices.hpp"
#include "vulkan-helper/engine/graphics/RenderPassGraphGenerator.hpp"

namespace merutilm::rff2 {
    class RenderGraphDownsampleForBlur final : public vkh::RenderPassGraphGenerator {
    public:
        enum class DescIndexer : uint8_t { FOG, BLOOM };

        vkh::RenderPassAttachment *resultAttachment = nullptr;
        GPCDownsampleForBlur *downsample = nullptr;
        DescIndexer descIndexer;

        using RenderPassGraphGenerator::RenderPassGraphGenerator;

    protected:
        void configureAttachments() override {
            using namespace SharedImageContextIndices;
            resultAttachment = &appendAttachment(
                    VkAttachmentDescription{
                            .flags = 0,
                            .format = wc.getSharedImageContext()
                                              .getImageContextMF(MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_PRIMARY)[0]
                                              .imageFormat,
                            .samples = VK_SAMPLE_COUNT_1_BIT,
                            .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
                            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                            .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
                            .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
                            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                            .finalLayout = VK_IMAGE_LAYOUT_GENERAL,
                    },
                    wc.getSharedImageContext().getImageContextMF(MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_PRIMARY));
        }
        void configurePipelines() override {

            registerPipeline<GPCDownsampleForBlur>(
                    &downsample, {},
                    {resultAttachment,
                     {vkh::RenderPassAttachmentType::COLOR, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},
                     std::nullopt,
                     std::nullopt},
                    [this] {
                        return vkh::DescIndexPicker{descIndexer == DescIndexer::FOG
                                                            ? GPCDownsampleForBlur::DESC_INDEX_RESAMPLE_IMAGE_FOG
                                                            : GPCDownsampleForBlur::DESC_INDEX_RESAMPLE_IMAGE_BLOOM};
                    });
        }
    };
} // namespace merutilm::rff2
