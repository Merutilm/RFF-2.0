//
// Created by Claude Opus 5.6 on 2026-12-26.
//

#include "CPCLightRays.hpp"

#include "SharedImageContextIndices.hpp"
#include "desc/SharedDescriptorTemplate.hpp"
#include "vulkan-helper/util/BarrierUtils.hpp"

namespace merutilm::rff2 {
    void CPCLightRays::updateQueue(vkh::DescriptorUpdateQueue &queue, const uint32_t frameIndex) {
        // no operation
    }

    void CPCLightRays::cmdLightRays(const uint32_t frameIndex) {
        const VkCommandBuffer cbh = wc.getCommandBufferGroup().getCommandBuffer(frameIndex).getCommandBufferHandle();
        const auto &dst = getDescriptor(SET_LIGHT_RAYS_IMAGE)
                                  .get<vkh::StorageImage>(0, BINDING_LIGHT_RAYS_DST)
                                  .getImageContextMF()[frameIndex];

        vkh::BarrierUtils::cmdImageMemoryBarrier(cbh, dst.image, 0, VK_ACCESS_SHADER_WRITE_BIT,
                                                 VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL,
                                                 VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                                                 VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
        cmdRender(cbh, frameIndex, {});
    }

    void CPCLightRays::pipelineInitialized() {
        // no operation
    }

    void CPCLightRays::renderContextRefreshed() {
        using namespace SharedImageContextIndices;
        auto &sic = wc.getSharedImageContext();
        const auto &src = sic.getImageContextMF(MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_PRIMARY);
        const auto &dst = sic.getImageContextMF(MF_MAIN_RENDER_DOWNSAMPLED_IMAGE_LIGHT_RAYS);

        setExtent(src[0].extent);
        auto &desc = getDescriptor(SET_LIGHT_RAYS_IMAGE);
        desc.get<vkh::StorageImage>(0, BINDING_LIGHT_RAYS_SRC).setImageContextMF(src);
        desc.get<vkh::StorageImage>(0, BINDING_LIGHT_RAYS_DST).setImageContextMF(dst);

        writeDescriptorMF([&desc](vkh::DescriptorUpdateQueue &queue, const uint32_t frameIndex) {
            desc.queue(queue, frameIndex, {}, {BINDING_LIGHT_RAYS_SRC, BINDING_LIGHT_RAYS_DST});
        });
    }

    void CPCLightRays::configurePushConstant(vkh::PipelineLayoutManager &pipelineLayoutManager) {
        // no operation
    }

    void CPCLightRays::configureDescriptors(std::vector<vkh::Descriptor *> &descriptors) {
        using namespace SharedDescriptorTemplate;
        auto descManager = vkh::DescriptorManager();
        descManager.appendStorageImage(BINDING_LIGHT_RAYS_SRC, VK_SHADER_STAGE_COMPUTE_BIT,
                                       std::make_unique<vkh::StorageImage>(wc.core, true));
        descManager.appendStorageImage(BINDING_LIGHT_RAYS_DST, VK_SHADER_STAGE_COMPUTE_BIT,
                                       std::make_unique<vkh::StorageImage>(wc.core, true));

        appendUniqueDescriptor(SET_LIGHT_RAYS_IMAGE, descriptors, std::move(descManager));
        appendDescriptor<DescLightRays>(SET_LIGHT_RAYS, descriptors);
    }
} // namespace merutilm::rff2
