#include "overlay_internal.hpp"
#include "camera_internal.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cgpui::maps {

void OverlayLayer::clear() {
  features_.clear();
  paths_.clear();
  labels_.clear();
  visible_.clear();
}

std::span<const OverlayItem> OverlayLayer::visible() const { return visible_; }
std::span<const OverlayLabel> OverlayLayer::labels() const { return labels_; }

void OverlayLayer::layout(const MapCamera& camera) {
  paths_.clear();
  labels_.clear();
  visible_.clear();
  view_ = camera.bounds();
  const auto [w, h] = view_.size;
  const auto [left, top] = view_.origin;
  if (!w || !h) return;
  const auto center = camera.center();
  const auto world = camera.world_width();
  const double u = detail::mercator_x(center.lon), v = detail::mercator_y(center.lat);
  const double cx = left + w * 0.5, cy = top + h * 0.5;

  // Translate the entire unwrapped path, never each longitude separately.
  // Keep the offset in double until each world copy is near the viewport.
  for (auto shape : {Shape::region, Shape::line, Shape::marker}) {
    const double pad = shape == Shape::marker ? detail::marker_radius :
                       shape == Shape::line ? detail::line_width / 2 : 0;
    for (std::size_t i = 0; i < features_.size(); ++i) {
      const auto& f = features_[i];
      if (f.shape != shape) continue;
      const auto [lo, hi] = std::ranges::minmax(f.points, {}, [](auto p) { return p[0]; });
      const auto first = static_cast<int>(std::ceil(u - hi[0] - (w * 0.5 + pad) / world));
      const auto last = static_cast<int>(std::floor(u - lo[0] + (w * 0.5 + pad) / world));
      for (auto copy = first; copy <= last; ++copy) {
        Path path{i, {}};
        path.points.reserve(f.points.size());
        double x1 = left + w, x2 = left, y1 = top + h, y2 = top;
        for (const auto [x, y] : f.points) {
          const auto px = cx + (x + copy - u) * world, py = cy + (y - v) * world;
          path.points.push_back({static_cast<float>(px), static_cast<float>(py)});
          x1 = std::min(x1, px - pad);
          x2 = std::max(x2, px + pad);
          y1 = std::min(y1, py - pad);
          y2 = std::max(y2, py + pad);
        }
        const auto x = std::max(left, static_cast<float>(x1));
        const auto y = std::max(top, static_cast<float>(y1));
        const auto width = std::min(left + w, static_cast<float>(x2)) - x;
        const auto height = std::min(top + h, static_cast<float>(y2)) - y;
        if (width <= 0 || height <= 0 || !detail::intersects_view(path.points, shape, view_)) continue;
        visible_.push_back({f.id, f.shape, f.name, {{x, y}, {width, height}}});
        paths_.push_back(std::move(path));
      }
    }
  }
  place_labels();
}

void OverlayLayer::place_labels() {
  if (paths_.empty() || visible_.back().shape != Shape::marker) return;
  const auto [left, top] = view_.origin;
  const auto [width, height] = view_.size;
  // Conservative 8px occupancy cells bound the work even for coincident
  // markers. Reserve all dots before placing text in front-to-back order.
  const auto cols = static_cast<int>(std::ceil(width / 8.0));
  const auto rows = static_cast<int>(std::ceil(height / 8.0));
  std::vector<bool> occupied(cols * rows);
  const auto visit = [&](Rect box, bool reserve) {
    const auto [x, y] = box.origin;
    const int x0 = std::clamp(static_cast<int>((x - left) / 8), 0, cols - 1);
    const int x1 = std::clamp(static_cast<int>((x - left + box.size.width) / 8), 0, cols - 1);
    const int y0 = std::clamp(static_cast<int>((y - top) / 8), 0, rows - 1);
    const int y1 = std::clamp(static_cast<int>((y - top + box.size.height) / 8), 0, rows - 1);
    for (auto j = y0; j <= y1; ++j) {
      for (auto i = x0; i <= x1; ++i) {
        if (reserve) occupied[j * cols + i] = true;
        else if (occupied[j * cols + i]) return false;
      }
    }
    return true;
  };
  for (const auto& item : visible_)
    if (item.shape == Shape::marker) visit(item.bounds, true);
  for (auto i = paths_.size(); i-- && visible_[i].shape == Shape::marker;) {
    const auto& item = visible_[i];
    const auto p = paths_[i].points.front();
    if (item.name.empty() || !contains(view_, p)) continue;
    float w = 14;
    for (unsigned char c : item.name) {
      if (c < 128) w += c == 'W' || c == 'M' ? 13 : 9;
      else if (c >= 192) w += 16;
    }
    constexpr float h = 22, gap = 16;
    if (w > width) continue;
    const Point slots[]{{p.x + gap, p.y - h / 2}, {p.x - gap - w, p.y - h / 2},
                        {p.x - w / 2, p.y - gap - h}, {p.x - w / 2, p.y + gap}};
    for (const auto origin : slots) {
      const Rect box{origin, {w, h}};
      if (origin.x < left || origin.y < top || origin.x + w > left + width ||
          origin.y + h > top + height || !visit(box, false)) continue;
      visit(box, true);
      labels_.push_back({item.id, item.name, p, box});
      break;
    }
  }
}

} // namespace cgpui::maps
