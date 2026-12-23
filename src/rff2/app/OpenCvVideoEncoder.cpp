//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#include "OpenCvVideoEncoder.hpp"

#include "opencv2/imgproc.hpp"
#include "vulkan-helper/engine/executor/ScopedNewCommandBufferExecutor.hpp"
#include "vulkan-helper/util/BarrierUtils.hpp"
#include "vulkan-helper/util/BufferImageContextUtils.hpp"

namespace merutilm::rff2 {
    OpenCvVideoEncoder::OpenCvVideoEncoder(const VideoEncoderInfo &info) :
        wc(info.wc), frame(info.frame),
        // reading the uncached memory by the CPU is extremely slow
        hostFrame(vkh::BufferContext::createContext(
                info.wc.core, {.size = info.frame.bufferSize,
                               .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                               .properties = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT |
                                             VK_MEMORY_PROPERTY_HOST_CACHED_BIT})) {
        vkh::BufferContext::mapMemory(wc.core, hostFrame);
        const cv::Size size(static_cast<int>(info.extent.width), static_cast<int>(info.extent.height));
        bgraImage = cv::Mat(size, CV_8UC4, hostFrame.mappedMemory);
        writer.open(info.path.string(), cv::CAP_FFMPEG, cv::VideoWriter::fourcc('a', 'v', 'c', '1'), info.fps, size);
    }

    OpenCvVideoEncoder::~OpenCvVideoEncoder() {
        vkh::BufferContext::unmapMemory(wc.core, hostFrame);
        vkh::BufferContext::destroyContext(wc.core, hostFrame);
    }

    bool OpenCvVideoEncoder::write() {
        {
            const vkh::ScopedNewCommandBufferExecutor executor(wc.core, wc.getCommandPool());
            const VkCommandBuffer cbh = executor.getCommandBuffer().getCommandBufferHandle();
            vkh::BarrierUtils::cmdBufferMemoryBarrier(cbh, VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
                                                      frame.buffer, 0, frame.bufferSize,
                                                      VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                                                      VK_PIPELINE_STAGE_TRANSFER_BIT);
            vkh::BufferImageContextUtils::cmdCopyBuffer(executor.getCommandBuffer(), frame, hostFrame);
            vkh::BarrierUtils::cmdBufferMemoryBarrier(cbh, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT,
                                                      hostFrame.buffer, 0, hostFrame.bufferSize,
                                                      VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT);
        }
        cv::cvtColor(bgraImage, bgrImage, cv::COLOR_BGRA2BGR);
        writer.write(bgrImage);
        return true;
    }

    bool OpenCvVideoEncoder::finish() {
        writer.release();
        return true;
    }
} // namespace merutilm::rff2
