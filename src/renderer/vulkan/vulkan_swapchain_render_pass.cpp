#include "vulkan_internal.hpp"
#include "vulkan_create_child_internal.hpp"
#include "vulkan_ui_color_dependency_internal.hpp"

namespace cgpui {

Result<void> VulkanRendererState::create_swapchain_render_pass(
    VulkanSwapchainResources& resources, bool partial_redraw) {
  VkAttachmentDescription color_attachment{
      .format = resources.format,
      .samples = VK_SAMPLE_COUNT_1_BIT,
      .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
      .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
      .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
      .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
      .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
      .finalLayout = presented_image_layout(),
  };
  const VkAttachmentReference color_attachment_reference{
      .attachment = 0,
      .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
  };
  const VkSubpassDescription subpass{
      .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
      .colorAttachmentCount = 1,
      .pColorAttachments = &color_attachment_reference,
  };
  const VkRenderPassCreateInfo render_pass_info{
      .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
      .attachmentCount = 1,
      .pAttachments = &color_attachment,
      .subpassCount = 1,
      .pSubpasses = &subpass,
      .dependencyCount = 1,
      .pDependencies = &vulkan_ui_color_dependency,
  };
  auto result = vulkan_create_child(device_, vkCreateRenderPass, render_pass_info,
                                    resources.render_pass, "vkCreateRenderPass failed");
  if (!result || !partial_redraw) return result;

  // CLEAR applies only inside renderArea. Keep the rest of this reacquired
  // image intact; changing the initial layout preserves pass compatibility.
  color_attachment.initialLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
  return vulkan_create_child(device_, vkCreateRenderPass, render_pass_info,
                             resources.damage_pass, "vkCreateRenderPass failed for partial redraw");
}

Result<void> VulkanRendererState::create_swapchain_framebuffers(
    VulkanSwapchainResources& resources) {
  resources.framebuffers.reserve(resources.image_views.size());
  for (VkImageView image_view : resources.image_views) {
    VkFramebuffer framebuffer = VK_NULL_HANDLE;
    const VkFramebufferCreateInfo framebuffer_info{
        .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
        .renderPass = resources.render_pass,
        .attachmentCount = 1,
        .pAttachments = &image_view,
        .width = resources.extent.width,
        .height = resources.extent.height,
        .layers = 1,
    };
    if (auto result = require_vk_success(
            vkCreateFramebuffer(
                device_, &framebuffer_info, nullptr, &framebuffer),
            "vkCreateFramebuffer failed");
        !result) {
      return std::unexpected(result.error());
    }
    resources.framebuffers.push_back(framebuffer);
  }
  return {};
}

} // namespace cgpui
