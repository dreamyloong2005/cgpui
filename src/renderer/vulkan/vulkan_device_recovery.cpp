#include "vulkan_state_internal.hpp"

#include <limits>

namespace cgpui {

Result<void> VulkanRendererState::require_live_device() const {
  if (device_recovery_error_) return std::unexpected(*device_recovery_error_);
  if (device_recovery_terminal_ || device_ == VK_NULL_HANDLE) {
    return std::unexpected(vulkan_error(ErrorCode::renderer_initialization_failed,
        "Vulkan device is unavailable"));
  }
  return {};
}

Result<void> VulkanRendererState::recover_after_device_loss(
    VkResult failure, std::string_view message, LossSite site) {
  // Native evidence is mandatory: OOM/invalid commands/surface statuses cannot
  // authorize destructive device recovery, nor can flattened message text.
  if (failure == VK_SUCCESS) return {};
  if (failure != VK_ERROR_DEVICE_LOST) return require_vk_success(failure, std::string(message));
  if (device_recovery_terminal_) return require_live_device();
  // Block new work before any diagnostic allocation or retirement attempt.
  device_recovery_terminal_ = true;
  native_.revoke_device();
  presentation_blocked_ = true;
  image_restore_pending_ = true;
  device_recovery_error_ = vulkan_error(ErrorCode::renderer_initialization_failed,
      std::string(message) + "; Vulkan device recovery did not complete");
  const VkPhysicalDevice preferred = physical_device_;
  const auto status = destroy_device_resources(site != LossSite::idle_wait);
  if (status != VK_SUCCESS) {
    device_recovery_error_->message += "; old device retirement unconfirmed: " + std::to_string(status);
    return require_live_device();
  }
  if (device_generation_ == std::numeric_limits<std::uint64_t>::max()) {
    device_recovery_error_->message += "; device generation exhausted";
    return require_live_device();
  }
  try {
    auto recreated = select_physical_device(preferred);
    if (recreated) recreated = create_device_resources();
    if (!recreated) {
      (void)destroy_device_resources(false); // New candidate never submitted work.
      device_recovery_error_->message += "; " + recreated.error().message;
      return require_live_device();
    }
  } catch (...) {
    // Allocation/host exceptions must not leave a partially created GPU cohort.
    // The terminal guard remains set; callers cannot repeat the failed rebuild.
    (void)destroy_device_resources(false);
    throw;
  }
  ++device_generation_;
  device_recovery_error_.reset();
  device_recovery_terminal_ = false;
  presentation_blocked_ = false;
  return std::unexpected(vulkan_error(ErrorCode::frame_retry_required,
      "Vulkan device was recreated; the lost frame was not presented"));
}

} // namespace cgpui
