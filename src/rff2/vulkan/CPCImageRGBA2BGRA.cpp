//
// Created by Merutilm on 2025-09-10.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#include "CPCImageRGBA2BGRA.hpp"

#include "../constants/ExternalMemoryConstants.hpp"
#include "SharedImageContextIndices.hpp"
#include "vulkan-helper/engine/repo/GlobalSamplerRepo.hpp"


namespace merutilm::rff2 {
    CPCImageRGBA2BGRA::~CPCImageRGBA2BGRA() {
        destroyBuffer(outputBuffer);
        destroyBuffer(textMaskBuffer);
    }

    void CPCImageRGBA2BGRA::updateQueue(vkh::DescriptorUpdateQueue &queue, uint32_t frameIndex) {
        //noop
    }

    void CPCImageRGBA2BGRA::pipelineInitialized() {
        //noop
    }

    void CPCImageRGBA2BGRA::renderContextRefreshed() {
        using namespace SharedImageContextIndices;
        auto &desc = getDescriptor(SET_INFO);
        auto &prevImg = desc.get<vkh::CombinedImageSampler>(0, BINDING_PREV_IMAGE_SAMPLER);
        prevImg.setImageContextMF(wc.getSharedImageContext().getImageContextMF(MF_MAIN_RENDER_IMAGE_SECONDARY));
        const auto &extent = prevImg.getImageContextMF()[0].extent;
        setExtent(extent);
        const bool shareable = wc.core.getPhysicalDeviceLoader().isDeviceExtensionEnabled(
                Constants::ExternalMemory::EXTENSION);
        reloadBuffer(outputBuffer,
                     {.size = static_cast<VkDeviceSize>(extent.width) * extent.height * sizeof(uint32_t),
                      .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                      .properties = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
                      .exportHandleTypes = shareable ? static_cast<VkFlags>(Constants::ExternalMemory::HANDLE_TYPE) : 0},
                     BINDING_OUTPUT_SSBO);
        setTextMask({});
        writeDescriptorMF([&desc](vkh::DescriptorUpdateQueue &queue, const uint32_t frameIndex) {
            desc.queue(queue, frameIndex, {}, {BINDING_PREV_IMAGE_SAMPLER});
        });
    }

    void CPCImageRGBA2BGRA::setTextMask(const cv::Mat &mask) {
        const std::array extent = {static_cast<uint32_t>(mask.cols), static_cast<uint32_t>(mask.rows)};
        const size_t maskSize = mask.total() * sizeof(uint32_t);
        // the array in the shader must have at least one element
        if (const size_t required = sizeof(extent) + std::max(maskSize, sizeof(uint32_t));
            textMaskBuffer.bufferSize < required) {
            reloadBuffer(textMaskBuffer,
                         {.size = required,
                          .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                          .properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT},
                         BINDING_TEXT_MASK_SSBO);
            vkh::BufferContext::mapMemory(wc.core, textMaskBuffer);
        }
        memcpy(textMaskBuffer.mappedMemory, extent.data(), sizeof(extent));
        if (maskSize > 0)
            memcpy(textMaskBuffer.mappedMemory + sizeof(extent), mask.data, maskSize);
    }

    void CPCImageRGBA2BGRA::reloadBuffer(vkh::BufferContext &context, const vkh::BufferInitInfo &info,
                                         const uint32_t binding) {
        wc.core.getLogicalDevice().waitDeviceIdle();
        destroyBuffer(context);
        context = vkh::BufferContext::createContext(wc.core, info);
        auto &desc = getDescriptor(SET_INFO);
        desc.get<vkh::ExternShaderStorage>(0, binding).context = context;
        writeDescriptorMF([&desc, binding](vkh::DescriptorUpdateQueue &queue, const uint32_t frameIndex) {
            desc.queue(queue, frameIndex, {}, {binding});
        });
    }

    void CPCImageRGBA2BGRA::destroyBuffer(vkh::BufferContext &context) const {
        if (context.buffer == VK_NULL_HANDLE)
            return;
        if (context.mappedMemory != nullptr)
            vkh::BufferContext::unmapMemory(wc.core, context);
        vkh::BufferContext::destroyContext(wc.core, context);
        context = {};
    }

    void CPCImageRGBA2BGRA::configurePushConstant(vkh::PipelineLayoutManager & pipelineLayoutManager) {
        //noop
    }

    void CPCImageRGBA2BGRA::configureDescriptors(std::vector<vkh::Descriptor *> &descriptors) {
        auto descManager = vkh::DescriptorManager();
        vkh::Sampler & sampler = pickFromGlobalRepository<vkh::GlobalSamplerRepo, vkh::Sampler &>(
           VkSamplerCreateInfo{
               .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
               .pNext = nullptr,
               .flags = 0,
               .magFilter = VK_FILTER_NEAREST,
               .minFilter = VK_FILTER_NEAREST,
               .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
               .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
               .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
               .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,
               .mipLodBias = 0,
               .anisotropyEnable = VK_FALSE,
               .maxAnisotropy = 0,
               .compareEnable = VK_FALSE,
               .compareOp = VK_COMPARE_OP_ALWAYS,
               .minLod = 0,
               .maxLod = 0,
               .borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK,
               .unnormalizedCoordinates = VK_TRUE
           });
        descManager.appendCombinedImgSampler(BINDING_PREV_IMAGE_SAMPLER, VK_SHADER_STAGE_COMPUTE_BIT, std::make_unique<vkh::CombinedImageSampler>(wc.core, sampler, true));

        for (const uint32_t binding: {BINDING_OUTPUT_SSBO, BINDING_TEXT_MASK_SSBO}) {
            descManager.appendExternSSBO(
                    binding, VK_SHADER_STAGE_COMPUTE_BIT,
                    std::make_unique<vkh::ExternShaderStorage>(engine.getSharedResource().dummyBuffer));
        }

        appendUniqueDescriptor(SET_INFO, descriptors, std::move(descManager));
    }
}
