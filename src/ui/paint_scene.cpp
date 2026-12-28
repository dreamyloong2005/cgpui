#include "cgpui/ui/paint.hpp"
#include "cgpui/renderer/scene_pass.hpp"

#include <cmath>
#include <utility>

namespace cgpui {

bool PaintList::draw_scene(Rect bounds, ImageAssetId id,
                           const std::shared_ptr<const ScenePass>& scene, DpiScale scale) {
  const auto width = std::ceil(static_cast<double>(bounds.size.width) * scale.value);
  const auto height = std::ceil(static_cast<double>(bounds.size.height) * scale.value);
  if (!scene || !id.value || !(scale.value > 0) ||
      !(width > 0 && width <= 4096 && height > 0 && height <= 4096) ||
      !std::isfinite(bounds.origin.x + bounds.size.width) ||
      !std::isfinite(bounds.origin.y + bounds.size.height)) return false;

  // Keep the ordinary image path for transform, clip, order and opacity.
  // The attachment is GPU-only: no bitmap, CPU stride or upload request.
  auto retained = scene; // May be a reference into commands_ before append.
  draw_image(bounds, {.id = id, .logical_size = bounds.size,
      .pixel_width = static_cast<std::uint32_t>(width),
      .pixel_height = static_cast<std::uint32_t>(height)});
  commands_.back().image.scene = std::move(retained);
  return true;
}

} // namespace cgpui
