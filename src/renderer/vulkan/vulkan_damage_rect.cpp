#include "vulkan_damage_rect_internal.hpp"

#include <algorithm>
#include <cstdint>

namespace cgpui {
namespace {

std::int64_t right(VkRect2D rect) { return std::int64_t{rect.offset.x} + rect.extent.width; }
std::int64_t bottom(VkRect2D rect) { return std::int64_t{rect.offset.y} + rect.extent.height; }

VkRect2D pixels(std::int32_t x, std::int32_t y, std::int64_t end_x, std::int64_t end_y) {
  if (end_x <= x || end_y <= y) return {};
  return {{x, y}, {static_cast<std::uint32_t>(end_x - x), static_cast<std::uint32_t>(end_y - y)}};
}

} // namespace

VkRect2D vulkan_intersect_damage(VkRect2D a, VkRect2D b) noexcept {
  return pixels(std::max(a.offset.x, b.offset.x), std::max(a.offset.y, b.offset.y),
                std::min(right(a), right(b)), std::min(bottom(a), bottom(b)));
}

VkRect2D vulkan_cover_damage(VkRect2D a, VkRect2D b) noexcept {
  // Both inputs are clipped to the same framebuffer before taking the union.
  if (!a.extent.width || !a.extent.height) return b;
  if (!b.extent.width || !b.extent.height) return a;
  return pixels(std::min(a.offset.x, b.offset.x), std::min(a.offset.y, b.offset.y),
                std::max(right(a), right(b)), std::max(bottom(a), bottom(b)));
}

} // namespace cgpui
