#include "vulkan_internal.hpp"
#include "vulkan_create_child_internal.hpp"

namespace cgpui {

Result<void> VulkanRendererState::create_command_pool() {
  const VkCommandPoolCreateInfo create_info{
      .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
      .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
      .queueFamilyIndex = graphics_queue_family_,
  };
  return vulkan_create_child(device_, vkCreateCommandPool, create_info, command_pool_,
                             "vkCreateCommandPool failed");
}

void VulkanRendererState::destroy_sync_objects() {
  wayland_image_.reset();
  if (in_flight_ != VK_NULL_HANDLE) {
    vkDestroyFence(device_, in_flight_, nullptr);
    in_flight_ = VK_NULL_HANDLE;
  }
  destroy_render_finished_semaphores();
  if (image_available_ != VK_NULL_HANDLE) {
    vkDestroySemaphore(device_, image_available_, nullptr);
    image_available_ = VK_NULL_HANDLE;
  }
}

Result<void> VulkanRendererState::create_sync_objects() {
  destroy_sync_objects();

  const VkSemaphoreCreateInfo semaphore_info{
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
  };
  const VkFenceCreateInfo fence_info{
      .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
      .flags = VK_FENCE_CREATE_SIGNALED_BIT,
  };
  if (auto result = vulkan_create_child(device_, vkCreateSemaphore, semaphore_info,
                                        image_available_, "vkCreateSemaphore failed");
      !result) {
    return result;
  }
  if (auto result = create_render_finished_semaphores(); !result) {
    destroy_sync_objects();
    return result;
  }
  if (auto result = vulkan_create_child(device_, vkCreateFence, fence_info,
                                        in_flight_, "vkCreateFence failed");
      !result) {
    destroy_sync_objects();
    return result;
  }

  return {};
}

void VulkanRendererState::destroy_render_finished_semaphores() {
  for (VkSemaphore semaphore : render_finished_) {
    if (semaphore != VK_NULL_HANDLE) {
      vkDestroySemaphore(device_, semaphore, nullptr);
    }
  }
  render_finished_.clear();
}

// Recreated with the swapchain once the surface queues are idle.
Result<void> VulkanRendererState::create_render_finished_semaphores() {
  destroy_render_finished_semaphores();
  const VkSemaphoreCreateInfo semaphore_info{
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
  };
  render_finished_.assign(swapchain_images_.size(), VK_NULL_HANDLE);
  for (VkSemaphore& semaphore : render_finished_) {
    if (auto result = vulkan_create_child(device_, vkCreateSemaphore, semaphore_info,
                                          semaphore, "vkCreateSemaphore failed");
        !result) {
      destroy_render_finished_semaphores();
      return result;
    }
  }
  return {};
}

} // namespace cgpui
