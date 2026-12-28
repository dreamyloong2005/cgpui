#pragma once

#include "vulkan_platform_internal.hpp"

namespace cgpui {

// UI pipelines are shared by the swapchain and the backdrop passes. Keep
// their external dependency identical. Resuming a sampled backdrop with
// LOAD reads the previous color after the implicit attachment transition;
// synchronizing writes alone does not cover that read.
inline constexpr VkSubpassDependency vulkan_ui_color_dependency{
    .srcSubpass = VK_SUBPASS_EXTERNAL,
    .dstSubpass = 0,
    .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
    .dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
    .srcAccessMask = 0,
    .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
};

} // namespace cgpui
