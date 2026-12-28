#include "cgpui/dock/display.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {

Point DockClient::to_desktop(Point p) const {
  return {origin.x + p.x * units_per_pixel, origin.y + p.y * units_per_pixel};
}

Point DockClient::from_desktop(Point p) const {
  return {(p.x - origin.x) / units_per_pixel, (p.y - origin.y) / units_per_pixel};
}

Rect constrain_dock_frame(Rect bounds, Size decoration, std::span<const DockDisplay> displays) {
  // Prefer the output containing the title bar's origin. If that output
  // disappeared, use the nearest remaining work area, not display order.
  const DockDisplay* best = nullptr;
  float distance = 0;
  for (const auto& display : displays) {
    const Rect area = display.work;
    if (!(display.units_per_pixel > 0 && std::isfinite(display.units_per_pixel) &&
          area.size.width > 0 && area.size.height > 0)) continue;
    if (contains(area, bounds.origin)) {
      best = &display;
      break;
    }
    const float x = std::clamp(bounds.origin.x, area.origin.x, area.origin.x + area.size.width);
    const float y = std::clamp(bounds.origin.y, area.origin.y, area.origin.y + area.size.height);
    const float d = std::hypot(bounds.origin.x - x, bounds.origin.y - y);
    if (!best || d < distance) {
      distance = d;
      best = &display;
    }
  }
  if (!best) return bounds;
  const auto& area = best->work;
  const float scale = best->units_per_pixel;
  const auto fit = [scale](float& origin, float& extent, float border, float start, float size) {
    const auto available = std::max(1.0F, size / scale - border);
    extent = std::clamp(extent, 1.0F, available);
    origin = std::clamp(origin, start, start + std::max(0.0F, size - (extent + border) * scale));
  };
  fit(bounds.origin.x, bounds.size.width, decoration.width, area.origin.x, area.size.width);
  fit(bounds.origin.y, bounds.size.height, decoration.height, area.origin.y, area.size.height);
  return bounds;
}

} // namespace cgpui
