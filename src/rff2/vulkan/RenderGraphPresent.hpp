//
// Created by Merutilm on 2025-08-28.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include "GPCPresent.hpp"
#include "vulkan-helper/engine/graphics/RenderPassGraphGenerator.hpp"

namespace merutilm::rff2 {
    class RenderGraphPresent final : public vkh::RenderPassGraphGenerator {
    public:
        vkh::RenderPassAttachment *swapchainAttachment = nullptr;

        GPCPresent *present = nullptr;

        using RenderPassGraphGenerator::RenderPassGraphGenerator;

    protected:
        void configureAttachments() override {

            swapchainAttachment =
                    &appendAttachment(VkAttachmentDescription{.flags = 0,
                                       .format = wc.core.getPhysicalDeviceLoader().getPrimarySurfaceFormat(),
                                       .samples = VK_SAMPLE_COUNT_1_BIT,
                                       .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
                                       .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
                                       .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
                                       .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
                                       .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                                       .finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR}, // skip imgui render
                                      swapchainImageContextGetter());
        }

        void configurePipelines() override {

            registerPipeline<GPCPresent>(
                    &present, {},
                    {swapchainAttachment,
                     {vkh::RenderPassAttachmentType::COLOR, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},
                     std::nullopt,
                     std::nullopt},
                    [] {
                        return vkh::DescIndexPicker{};
                    });
        }
    };
} // namespace merutilm::rff2
