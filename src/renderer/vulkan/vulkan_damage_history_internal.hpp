#pragma once

#include "vulkan_damage_frame_internal.hpp"

#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace cgpui {

// A slot names a swapchain image, not a frame in flight. Acquire consumes the
// old snapshot; only an unambiguous successful presentation can publish a new one.
class VulkanDamageHistory {
 public:
  void reset(std::size_t image_count);
  void invalidate() noexcept;
  void begin(VkExtent2D extent, Color clear, std::span<const VulkanFrameDrawOrderEntry> order) noexcept;
  [[nodiscard]] VulkanDamageFrame* candidate() const noexcept;
  [[nodiscard]] VkRect2D acquire(std::size_t image_index, bool retiring) noexcept;
  void presented() noexcept;

 private:
  std::vector<std::unique_ptr<VulkanDamageFrame>> images_;
  std::unique_ptr<VulkanDamageFrame> pending_;
  std::optional<std::size_t> acquired_;
};

} // namespace cgpui
