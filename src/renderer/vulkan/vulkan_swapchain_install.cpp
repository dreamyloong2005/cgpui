#include "vulkan_state_internal.hpp"

namespace cgpui {

std::vector<VulkanFrameCommandReuseState> VulkanRendererState::prepare_swapchain_install(
    VulkanSwapchainResources& resources) {
  // Complete all allocating install steps before transferring any native
  // handle/vector into state. Failed candidates still belong to this device.
  try {
    std::vector<VulkanFrameCommandReuseState> command_reuse(resources.command_buffers.size());
    if (resources.damage_pass != VK_NULL_HANDLE) {
      damage_history_.reset(resources.images.size());
    }
    return command_reuse;
  } catch (...) {
    damage_history_ = {};
    destroy_swapchain_resources(resources);
    throw;
  }
}

} // namespace cgpui
