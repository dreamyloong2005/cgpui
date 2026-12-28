#include "vulkan_internal.hpp"
#include "vulkan_surface_composition_internal.hpp"

namespace cgpui {

Result<VulkanSwapchainResources> VulkanRendererState::create_swapchain_resources(
    VkSwapchainKHR old_swapchain,
    bool* retired_old_swapchain) {
  if (retired_old_swapchain != nullptr) *retired_old_swapchain = false;
  if (composition_surface()) return create_composition_resources(retired_old_swapchain);

  auto details = query_vulkan_swapchain_surface(physical_device_, surface_);
  if (!details) return std::unexpected(details.error());

  const VulkanSwapchainCreatePlan plan =
      build_vulkan_swapchain_create_plan(
          *details,
          descriptor_.framebuffer_size,
          descriptor_.transparent_background,
          graphics_queue_family_,
          present_queue_family_);
  const VkSwapchainCreateInfoKHR create_info =
      make_vulkan_swapchain_create_info(plan, surface_, old_swapchain);

  VulkanSwapchainResources resources{
      .format = plan.surface_format.format,
      .extent = plan.extent,
      .image_usage = plan.image_usage,
      .present_pacing = plan.present_pacing,
  };
  try {
    // Passing oldSwapchain retires it even when creation fails.
    if (retired_old_swapchain != nullptr && old_swapchain != VK_NULL_HANDLE) *retired_old_swapchain = true;
    if (auto result = require_vk_success(
            vkCreateSwapchainKHR(
                device_, &create_info, nullptr, &resources.swapchain),
            "vkCreateSwapchainKHR failed");
        !result) {
      return std::unexpected(result.error());
    }
    if (auto result = populate_swapchain_images(resources); !result) {
      destroy_swapchain_resources(resources);
      return std::unexpected(result.error());
    }
    if (auto result = create_swapchain_targets(resources, create_info.clipped == VK_FALSE); !result) {
      destroy_swapchain_resources(resources);
      return std::unexpected(result.error());
    }

    surface_composition_ = vulkan_surface_composition(
        details->capabilities.supportedCompositeAlpha,
        descriptor_.transparent_background);
    return resources;
  } catch (...) {
    destroy_swapchain_resources(resources);
    throw;
  }
}

// Views, render pass, pipelines, framebuffers and command buffers over
// resources.images; the caller destroys `resources` when this fails.
Result<void> VulkanRendererState::create_swapchain_targets(
    VulkanSwapchainResources& resources, bool partial_redraw) {
  if (auto result = create_swapchain_image_views(resources); !result) {
    return result;
  }
  if (auto result = create_swapchain_render_pass(resources, partial_redraw); !result) {
    return result;
  }
  if (auto result = vulkan_create_text_pipeline_resources(
          device_,
          resources.render_pass,
          glyph_atlas_resources_.descriptor_set_layout,
          resources.text_pipeline);
      !result) {
    return result;
  }
  if (auto result = vulkan_create_image_pipeline_resources(
          device_,
          resources.render_pass,
          image_texture_resources_.descriptor_set_layout,
          resources.image_pipeline);
      !result) {
    return result;
  }
  if (auto result = vulkan_create_rounded_rect_pipeline_resources(
          device_,
          resources.render_pass,
          resources.rounded_rect_pipeline);
      !result) {
    return result;
  }
  if (auto result = create_swapchain_framebuffers(resources); !result) {
    return result;
  }
  return allocate_swapchain_command_buffers(resources);
}

} // namespace cgpui
