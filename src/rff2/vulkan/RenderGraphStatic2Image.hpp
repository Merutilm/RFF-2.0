//
// Created by Merutilm on 2025-09-08.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include "GPCStaticImage2Map.hpp"
#include "SharedImageContextIndices.hpp"
#include "vulkan-helper/engine/graphics/RenderPassGraphGenerator.hpp"

namespace merutilm::rff2 {
    class RenderGraphStatic2Image final : public vkh::RenderPassGraphGenerator {
    public:
        vkh::RenderPassAttachment *resultAttachment = nullptr;

        GPCStaticImage2Map *static2Image = nullptr;

        using RenderPassGraphGenerator::RenderPassGraphGenerator;

    protected:
        void configureAttachments() override {
            using namespace SharedImageContextIndices;
            resultAttachment = &appendAttachment(
                    VkAttachmentDescription{
                            .flags = 0,
                            .format = wc.getSharedImageContext()
                                              .getImageContextMF(MF_MAIN_RENDER_IMAGE_SECONDARY)[0]
                                              .imageFormat,
                            .samples = VK_SAMPLE_COUNT_1_BIT,
                            .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
                            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                            .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
                            .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
                            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                            .finalLayout = VK_IMAGE_LAYOUT_GENERAL,
                    },
                    wc.getSharedImageContext().getImageContextMF(MF_MAIN_RENDER_IMAGE_SECONDARY));
        }

        void configurePipelines() override {

            registerPipeline<GPCStaticImage2Map>(
                    &static2Image, {},
                    {resultAttachment,
                     {vkh::RenderPassAttachmentType::COLOR, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},
                     std::nullopt,
                     std::nullopt},
                    [] { return vkh::DescIndexPicker{}; });
        }
    };
} // namespace merutilm::rff2
