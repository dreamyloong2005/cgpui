#include "vulkan_damage_passes_test_support.hpp"

namespace cgpui_test {
void DamagePasses::record(VkFramebuffer target, VkRect2D area) noexcept {
  if (count_ < passes_.size()) passes_[count_] = {target, area};
  if (count_ <= passes_.size()) ++count_;
}

bool DamagePasses::matches(VkExtent2D extent, std::span<const VkExtent2D> blur_sizes) const noexcept {
  const auto backdrops = blur_sizes.size();
  if (backdrops > 2 || count_ != (backdrops ? 4 * backdrops + 2 : 1)) return false;
  const auto same = [](VkExtent2D a, VkExtent2D b) {
    return a.width == b.width && a.height == b.height;
  };
  for (unsigned i = 0; i < count_; ++i) {
    const auto [target, area] = passes_[i];
    const auto [x, y] = area.offset;
    const auto size = area.extent;
    if (!target || x < 0 || y < 0 || !size.width || !size.height ||
        std::uint64_t(x) + size.width > extent.width || std::uint64_t(y) + size.height > extent.height)
      return false;
    if (!backdrops) return true; // Single pass may be regional.
    if (x || y) return false;
    if (i == count_ - 1) {
      // The sole swapchain pass must be full and distinct from all temporary targets.
      return same(size, extent) && target != passes_[0].target &&
          target != passes_[1].target && target != passes_[2].target;
    }
    // Scene, downsample to ping, horizontal to pong, vertical to ping.
    const auto step = i % 4;
    if (target != passes_[step == 3 ? 1 : step].target) return false;
    if (!step) {
      if (!same(size, extent)) return false;
    } else if (target == passes_[0].target || passes_[1].target == passes_[2].target ||
               !same(size, blur_sizes[i / 4])) return false;
  }
  return false;
}
} // namespace cgpui_test
