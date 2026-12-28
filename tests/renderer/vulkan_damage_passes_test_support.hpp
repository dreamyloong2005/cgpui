#pragma once

#include "vulkan_loader_windows_internal.hpp"
#include <array>
#include <span>

namespace cgpui_test {
// Fixed storage: the Vulkan forwarding hook cannot throw. At most two
// backdrops in this workload; reject excess records rather than truncate.
class DamagePasses {
 public:
  void record(VkFramebuffer target, VkRect2D area) noexcept;
  [[nodiscard]] bool matches(VkExtent2D extent, std::span<const VkExtent2D> blur_sizes) const noexcept;

 private:
  struct Pass { VkFramebuffer target; VkRect2D area; };
  std::array<Pass, 10> passes_{};
  unsigned count_ = 0;
};
} // namespace cgpui_test
