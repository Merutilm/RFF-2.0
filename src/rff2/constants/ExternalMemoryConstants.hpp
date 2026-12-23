//
// Created by Claude Opus 5.6 on 2026-12-23.
//

#pragma once
#include <vulkan/vulkan.h>

/** The memory of Vulkan is shared with the other API by this handle type. */
namespace merutilm::rff2::Constants::ExternalMemory {
#ifdef _WIN32
    constexpr auto EXTENSION = "VK_KHR_external_memory_win32";
    constexpr VkExternalMemoryHandleTypeFlagBits HANDLE_TYPE = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_WIN32_BIT;
#else
    constexpr auto EXTENSION = "VK_KHR_external_memory_fd";
    constexpr VkExternalMemoryHandleTypeFlagBits HANDLE_TYPE = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT;
#endif
} // namespace merutilm::rff2::Constants::ExternalMemory
