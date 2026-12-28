#include "vulkan_internal.hpp"

namespace cgpui {

void VulkanRendererState::destroy_swapchain_resources(
    VulkanSwapchainResources& resources) {
  if (device_ != VK_NULL_HANDLE && command_pool_ != VK_NULL_HANDLE &&
      !resources.command_buffers.empty()) {
    vkFreeCommandBuffers(
        device_,
        command_pool_,
        static_cast<std::uint32_t>(resources.command_buffers.size()),
        resources.command_buffers.data());
  }

  for (auto framebuffer : resources.framebuffers) {
    vkDestroyFramebuffer(device_, framebuffer, nullptr);
  }

  vulkan_destroy_rounded_rect_pipeline_resources(
      device_, resources.rounded_rect_pipeline);
  vulkan_destroy_image_pipeline_resources(device_, resources.image_pipeline);
  vulkan_destroy_text_pipeline_resources(device_, resources.text_pipeline);

  for (VkRenderPass pass : {resources.damage_pass, resources.render_pass}) {
    if (pass != VK_NULL_HANDLE) vkDestroyRenderPass(device_, pass, nullptr);
  }

  for (auto image_view : resources.image_views) {
    vkDestroyImageView(device_, image_view, nullptr);
  }

  if (resources.swapchain != VK_NULL_HANDLE) {
    vkDestroySwapchainKHR(device_, resources.swapchain, nullptr);
  }
  resources = {};
}

void VulkanRendererState::destroy_swapchain() {
  if (wayland_image_) destroy_sync_objects(); // retire the unconsumed acquire semaphore too
  VulkanSwapchainResources resources{
      .swapchain = swapchain_,
      .format = swapchain_format_,
      .extent = swapchain_extent_,
      .image_usage = swapchain_image_usage_,
      .present_pacing = present_pacing_,
      .images = std::move(swapchain_images_),
      .image_views = std::move(swapchain_image_views_),
      .render_pass = render_pass_,
      .damage_pass = damage_pass_,
      .image_pipeline = image_pipeline_resources_,
      .text_pipeline = text_pipeline_resources_,
      .rounded_rect_pipeline = rounded_rect_pipeline_resources_,
      .framebuffers = std::move(framebuffers_),
      .command_buffers = std::move(command_buffers_),
  };
  command_reuse_states_.clear();
  damage_history_ = {};
  // Created lazily on the first frame that needs it.
  vulkan_destroy_rounded_rect_pipeline_resources(
      device_, box_shadow_pipeline_resources_);
  custom_effects_.release_pipelines(device_);
  swapchain_ = VK_NULL_HANDLE;
  swapchain_format_ = VK_FORMAT_UNDEFINED;
  swapchain_extent_ = VkExtent2D{};
  swapchain_image_usage_ = 0;
  present_pacing_ = {};
  render_pass_ = VK_NULL_HANDLE;
  damage_pass_ = VK_NULL_HANDLE;
  image_pipeline_resources_ = {};
  text_pipeline_resources_ = {};
  rounded_rect_pipeline_resources_ = {};
  destroy_swapchain_resources(resources);
}

void VulkanRendererState::install_swapchain(
    VulkanSwapchainResources&& resources) {
  auto command_reuse = prepare_swapchain_install(resources);
  swapchain_ = resources.swapchain;
  swapchain_format_ = resources.format;
  swapchain_extent_ = resources.extent;
  swapchain_image_usage_ = resources.image_usage;
  present_pacing_ = resources.present_pacing;
  swapchain_images_ = std::move(resources.images);
  swapchain_image_views_ = std::move(resources.image_views);
  render_pass_ = resources.render_pass;
  damage_pass_ = resources.damage_pass;
  image_pipeline_resources_ = resources.image_pipeline;
  text_pipeline_resources_ = resources.text_pipeline;
  rounded_rect_pipeline_resources_ = resources.rounded_rect_pipeline;
  framebuffers_ = std::move(resources.framebuffers);
  command_buffers_ = std::move(resources.command_buffers);
  command_reuse_states_ = std::move(command_reuse);
  resources.swapchain = VK_NULL_HANDLE;
  resources.render_pass = VK_NULL_HANDLE;
  resources.damage_pass = VK_NULL_HANDLE;
  resources.image_pipeline = {};
  resources.text_pipeline = {};
  resources.rounded_rect_pipeline = {};
  resources.format = VK_FORMAT_UNDEFINED;
  resources.extent = VkExtent2D{};
  resources.image_usage = 0;
  resources.present_pacing = {};
}

Result<void> VulkanRendererState::create_swapchain() {
  auto resources = create_swapchain_resources(VK_NULL_HANDLE);
  if (!resources) {
    return std::unexpected(resources.error());
  }

  install_swapchain(std::move(*resources));
  return {};
}

} // namespace cgpui
