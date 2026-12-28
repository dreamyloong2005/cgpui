#pragma once

#include "vulkan_platform_internal.hpp"

namespace cgpui {
class ComputePass;

[[nodiscard]] bool vulkan_compute_queue_supported(std::span<const VkQueueFamilyProperties> families,
                                                   std::uint32_t family);
[[nodiscard]] bool vulkan_compute_fits(const ComputePass& job, const VkPhysicalDeviceLimits& limits);

} // namespace cgpui
