#pragma once

#include "vulkan_platform_internal.hpp"

namespace cgpui {

// VK_SUCCESS means children can be destroyed, NOT that a frame completed.
// The injected wait allows testing permanent failures without stranding a GPU.
[[nodiscard]] VkResult vulkan_retirement_error(VkDevice device, PFN_vkDeviceWaitIdle wait) noexcept;

} // namespace cgpui
