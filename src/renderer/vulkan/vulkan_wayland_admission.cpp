#if defined(__linux__)
#include "vulkan_state_internal.hpp"

namespace cgpui {

Result<void> VulkanRendererState::admit_wayland_frame(const RenderFrame& frame) {
  if (!std::holds_alternative<WaylandSurfaceHandle>(descriptor_.native_surface)) return {};
  if (presentation_blocked_)
    return std::unexpected(vulkan_error(ErrorCode::renderer_initialization_failed,
        "Wayland presentation requires swapchain recreation"));
  if (wayland_image_) {
    if (wayland_image_->borrower)
      return std::unexpected(vulkan_error(ErrorCode::invalid_argument,
          "A Wayland frame is already open"));
    // An abandoned frame left image_available_ signalled. Reuse that image,
    // not a second acquire with the same binary semaphore.
    wayland_image_->borrower = &frame;
    return {};
  }

  // One frame in flight. Neither GPU retirement nor the compositor releasing
  // a buffer may block dispatch to other windows. No fence reset until submit.
  VulkanFrameDiagnosticTimer timer;
  const auto ready = vkWaitForFences(device_, 1, &in_flight_, VK_TRUE, 0);
  if (ready == VK_TIMEOUT)
    return std::unexpected(vulkan_error(ErrorCode::frame_not_ready, "Wayland frame still in flight"));
  if (ready != VK_SUCCESS)
    return recover_after_device_loss(ready, "Wayland frame retirement failed");
  timer.finish_stage(RendererFrameTimingStage::pacing_wait);
  std::uint32_t index = 0;
  const auto status = vkAcquireNextImageKHR(device_, swapchain_, 0, image_available_, VK_NULL_HANDLE, &index);
  timer.finish_stage(RendererFrameTimingStage::image_acquisition);
  if (status == VK_NOT_READY || status == VK_TIMEOUT)
    return std::unexpected(vulkan_error(ErrorCode::frame_not_ready, "Wayland image not ready"));
  if (status != VK_SUCCESS && status != VK_SUBOPTIMAL_KHR)
    return std::unexpected(complete_frame_acquisition(status).error());
  wayland_image_ = WaylandImage{&frame, index, status, timer.timings()};
  return {};
}

void VulkanRendererState::abandon_wayland_frame(const RenderFrame& frame) {
  if (wayland_image_ && wayland_image_->borrower == &frame) wayland_image_->borrower = nullptr;
}

Result<void> VulkanRendererState::claim_wayland_frame(const RenderFrame& frame) {
  if (!std::holds_alternative<WaylandSurfaceHandle>(descriptor_.native_surface)) return {};
  if (!wayland_image_ || wayland_image_->borrower != &frame)
    return std::unexpected(vulkan_error(ErrorCode::frame_retry_required,
        "Wayland frame belongs to a retired swapchain"));
  // Preparation can still fail before submission. Leave the unconsumed
  // reservation available for the next frame in that case.
  wayland_image_->borrower = nullptr;
  return {};
}

} // namespace cgpui
#endif
