#include "vulkan_internal.hpp"

#include <cstdio>

namespace cgpui {

VulkanRendererState::VulkanRendererState(RenderSurfaceDescriptor descriptor)
    : descriptor_(std::move(descriptor)) {}

VulkanRendererState::~VulkanRendererState() {
  if (surface_ != VK_NULL_HANDLE) {
    vkDestroySurfaceKHR(instance_, surface_, nullptr);
  }
  if (instance_ != VK_NULL_HANDLE) {
    vkDestroyInstance(instance_, nullptr);
  }
}

Result<std::shared_ptr<VulkanRendererState>> VulkanRendererState::create(
    RenderSurfaceDescriptor descriptor, bool producer) {
  const auto retire = [](VulkanRendererState* state) noexcept {
    const auto status = state->destroy_device_resources(true);
    if (status == VK_SUCCESS) {
      delete state;
      return;
    }
    // Returning from a destructor would still drop the composition presenter
    // and in-flight leases. Revoke admission but keep the entire hierarchy
    // alive until process exit when the driver cannot confirm retirement.
    state->close_native_passes();
    std::fprintf(stderr, "CGPUI: Vulkan shutdown wait failed (%d); retaining device and pending resources until process exit\n",
                 static_cast<int>(status));
  };
  auto renderer = std::shared_ptr<VulkanRendererState>(
      new VulkanRendererState(std::move(descriptor)), retire);
  renderer->native_.producer.requested = producer;
  if (producer && renderer->composition_surface())
    return std::unexpected(vulkan_error(ErrorCode::renderer_initialization_failed,
        "Vulkan producer requires a swapchain surface"));
  if (auto result = renderer->initialize_device_selection(); !result) {
    return std::unexpected(result.error());
  }
  if (auto result = renderer->create_instance(); !result) {
    return std::unexpected(result.error());
  }
  if (auto result = renderer->create_surface(); !result) {
    return std::unexpected(result.error());
  }
  if (auto result = renderer->select_physical_device(); !result) {
    return std::unexpected(result.error());
  }
  if (auto result = renderer->create_device_resources(); !result) {
    return std::unexpected(result.error());
  }
  renderer->device_generation_ = 1;
  return renderer;
}

} // namespace cgpui
