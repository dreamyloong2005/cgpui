#include "reader_hit_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <span>

namespace cgpui::pdf::detail {

std::optional<PageTarget> PaintedPages::hit(
    Point p, Rect viewport, int rotation, bool clamp) const {
  if (!std::isfinite(p.x) || !std::isfinite(p.y) || (!clamp && !contains(viewport, p))) return {};
  std::optional<PageTarget> result;
  double best = std::numeric_limits<double>::infinity();
  for (const auto& item : std::span(drawn).first(count)) {
    const auto [origin, size] = item.bounds;
    if (!clamp && !contains(item.bounds, p)) continue;
    // Clamp a captured drag to the nearest visible paper, not to an
    // invisible glyph in the cropped portion of a zoomed/adjacent page.
    const auto l = std::max(origin.x, viewport.origin.x);
    const auto t = std::max(origin.y, viewport.origin.y);
    const auto r = std::min(origin.x + size.width, viewport.origin.x + viewport.size.width);
    const auto b = std::min(origin.y + size.height, viewport.origin.y + viewport.size.height);
    if (!(l < r && t < b)) continue;
    const auto x = std::clamp(p.x, l, r), y = std::clamp(p.y, t, b);
    const double dx = double(p.x) - x, dy = double(p.y) - y;
    const auto distance = dx * dx + dy * dy;
    if (distance >= best) continue;
    best = distance;
    const auto inverse = [&](float px, float py) -> Point {
      const float u = std::clamp((px - origin.x) / size.width, 0.0F, 1.0F);
      const float v = std::clamp((py - origin.y) / size.height, 0.0F, 1.0F);
      if (rotation == 90) return {v, 1 - u};
      if (rotation == 180) return {1 - u, 1 - v};
      if (rotation == 270) return {1 - v, u};
      return {u, v};
    };
    const auto a = inverse(l, t), z = inverse(r, b);
    const Rect clip{{std::min(a.x, z.x), std::min(a.y, z.y)}, {std::abs(z.x - a.x), std::abs(z.y - a.y)}};
    result = PageTarget{item.page, inverse(x, y), clip, rotation % 180 ? Size{size.height, size.width} : size};
  }
  return result;
}

} // namespace cgpui::pdf::detail
