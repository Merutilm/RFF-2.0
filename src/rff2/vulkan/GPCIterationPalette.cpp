//
// Created by Merutilm on 2025-07-29.
// Modified by Claude Opus 5.6 on 2026-12-23.
//

#include "../vulkan/GPCIterationPalette.hpp"

#include "../settings/PerturbationMainIterator.hpp"
#include "../settings/ShdPaletteSettings.h"
#include "../util/Utilities.h"
#include "GPCSmoothZoom.hpp"
#include "SharedImageContextIndices.hpp"
#include "desc/SharedDescriptorTemplate.hpp"
#include "vulkan-helper/engine/repo/GlobalSamplerRepo.hpp"
#include "vulkan-helper/util/BufferImageContextUtils.hpp"
#include "vulkan-helper/util/DescriptorUpdater.hpp"

namespace merutilm::rff2 {
    vkh::PipelineSpecialization GPCIterationPalette::createSpecializationInfo() {
        auto values = Selectable::values<PerturbationMainIterator>();
        vkh::PipelineSpecialization specialization(values.size());
        specialization.appendEntry(SPECIALIZATION_PERTURBATION_MAIN_ITERATOR, std::move(values));
        return specialization;
    }


    void GPCIterationPalette::updateQueue(vkh::DescriptorUpdateQueue &queue, const uint32_t frameIndex) {
        //noop
    }
    void GPCIterationPalette::setPerturbationMainIterator(PerturbationMainIterator mainIterator) {
        specializationIndex = static_cast<uint32_t>(mainIterator);
    }




    void GPCIterationPalette::pipelineInitialized() {
        using namespace SharedDescriptorTemplate;
        auto &timeDesc = getDescriptor(SET_TIME);
        auto &iterDesc = getDescriptor(SET_ITERATION);
        writeDescriptorMF([&timeDesc, &iterDesc](vkh::DescriptorUpdateQueue &queue, const uint32_t frameIndex) {
            timeDesc.queue(queue, frameIndex, {}, {DescTime::BINDING_UBO_TIME});
            iterDesc.queue(queue, frameIndex, {}, {DescIteration::BINDING_UBO_ITERATION_INFO});
        });
    }

    void GPCIterationPalette::renderContextRefreshed() {
        auto &snapshotDesc = getDescriptor(SET_SNAPSHOT);
        snapshotDesc.get<vkh::CombinedImageSampler>(0, BINDING_SNAPSHOT_SAMPLER)
                .setImageContext(wc.getSharedImageContext().getImageContext(
                        SharedImageContextIndices::MAIN_RENDER_IMAGE_SNAPSHOT));

        writeDescriptorMF([&snapshotDesc](vkh::DescriptorUpdateQueue &queue, const uint32_t frameIndex) {
            snapshotDesc.queue(queue, frameIndex, {}, {BINDING_SNAPSHOT_SAMPLER});
        });
    }


    void GPCIterationPalette::configurePushConstant(vkh::PipelineLayoutManager &pipelineLayoutManager) {
        // noop
    }

    void GPCIterationPalette::configureDescriptors(std::vector<vkh::Descriptor *> &descriptors) {
        using namespace SharedDescriptorTemplate;
        vkh::Sampler &sampler = pickFromGlobalRepository<vkh::GlobalSamplerRepo, vkh::Sampler &>(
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
        auto snapshotManager = vkh::DescriptorManager();
        snapshotManager.appendCombinedImgSampler(BINDING_SNAPSHOT_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT,
                                                 std::make_unique<vkh::CombinedImageSampler>(wc.core, sampler, false));

        appendDescriptor<DescIteration>(SET_ITERATION, descriptors);
        appendDescriptor<DescPalette>(SET_PALETTE, descriptors);
        appendDescriptor<DescTime>(SET_TIME, descriptors);
        appendDescriptor<DescBatchResult>(SET_BATCH_RESULT, descriptors);
        appendDescriptor<DescSmoothZoom>(SET_SMOOTH_ZOOM, descriptors);
        appendUniqueDescriptor(SET_SNAPSHOT, descriptors, std::move(snapshotManager));
    }
} // namespace merutilm::rff2
