#include "vulkan_damage_pixel_test_support.hpp"

namespace cgpui_test {
// Compare the two full redraw references for this particular swapchain image.
// A regional sample must contain a change, and none outside its half-open bounds.
bool changes_inside(VkRect2D area, const cgpui::RendererFramePixels& before,
                    const cgpui::RendererFramePixels& after) {
  if (area.offset.x < 0 || area.offset.y < 0 || !after.valid() || !before.valid() ||
      before.width != after.width || before.height != after.height || before.encoding != after.encoding) return false;
  const auto left = static_cast<std::uint32_t>(area.offset.x);
  const auto top = static_cast<std::uint32_t>(area.offset.y);
  const auto right = std::uint64_t(left) + area.extent.width;
  const auto bottom = std::uint64_t(top) + area.extent.height;
  if (right > after.width || bottom > after.height) return false;
  bool changed = false;
  for (std::size_t i = 0; i < after.rgba8.size(); ++i) {
    if (before.rgba8[i] == after.rgba8[i]) continue;
    changed = true;
    const auto x = (i / 4) % after.width, y = (i / 4) / after.width;
    if (x < left || y < top || x >= right || y >= bottom) return false;
  }
  return changed;
}
} // namespace cgpui_test
