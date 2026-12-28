#include "overlay_internal.hpp"
#include "cgpui/raster/batch.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::maps {
namespace {

bool near_segment(Point p, Point a, Point b, double radius) {
  const double dx = static_cast<double>(b.x) - a.x, dy = static_cast<double>(b.y) - a.y;
  const double x = static_cast<double>(p.x) - a.x, y = static_cast<double>(p.y) - a.y;
  const double len = dx * dx + dy * dy;
  const auto t = len ? std::clamp((dx * x + dy * y) / len, 0.0, 1.0) : 0.0;
  return std::hypot(x - t * dx, y - t * dy) <= radius;
}

bool inside(std::span<const Point> ring, Point p) {
  bool odd = false;
  auto a = ring.back();
  for (auto b : ring) {
    if (near_segment(p, a, b, 0.0001)) return true;
    if ((a.y > p.y) != (b.y > p.y)) {
      const auto t = (static_cast<double>(p.y) - a.y) / (static_cast<double>(b.y) - a.y);
      if (p.x < std::lerp(static_cast<double>(a.x), static_cast<double>(b.x), t)) odd = !odd;
    }
    a = b;
  }
  return odd;
}

bool crosses(Point a, Point b, Rect view, double pad) {
  double first = 0, last = 1;
  const auto clip = [&](double from, double to, double low, double size) {
    if (from == to) return from >= low - pad && from <= low + size + pad;
    auto enter = (low - pad - from) / (to - from);
    auto exit = (low + size + pad - from) / (to - from);
    if (enter > exit) std::swap(enter, exit);
    first = std::max(first, enter);
    last = std::min(last, exit);
    return first <= last;
  };
  return clip(a.x, b.x, view.origin.x, view.size.width) && clip(a.y, b.y, view.origin.y, view.size.height);
}
} // namespace

bool detail::intersects_view(std::span<const Point> path, Shape shape, Rect view) {
  if (shape == Shape::marker) {
    const auto p = path.front();
    const auto x = std::clamp(p.x, view.origin.x, view.origin.x + view.size.width);
    const auto y = std::clamp(p.y, view.origin.y, view.origin.y + view.size.height);
    return std::hypot(x - p.x, y - p.y) < marker_radius;
  }
  const auto pad = shape == Shape::line ? line_width * 0.5 : 0;
  for (std::size_t j = 1; j < path.size(); ++j)
    if (crosses(path[j - 1], path[j], view, pad)) return true;
  // A region may contain the whole viewport without any intersecting edge.
  return shape == Shape::region &&
         (crosses(path.back(), path.front(), view, 0) || inside(path, view.origin));
}

std::optional<std::uint64_t> OverlayLayer::pick(Point point) const {
  if (!contains(view_, point)) return {};
  for (const auto& label : labels_)
    if (contains(label.bounds, point)) return label.id;
  for (auto i = paths_.size(); i-- > 0;) {
    const auto& item = visible_[i];
    const auto& path = paths_[i].points;
    if (item.shape == Shape::marker) {
      if (near_segment(point, path.front(), path.front(), detail::marker_radius)) return item.id;
    } else if (item.shape == Shape::line) {
      for (std::size_t j = 1; j < path.size(); ++j)
        if (near_segment(point, path[j - 1], path[j], 5)) return item.id;
    } else if (inside(path, point)) return item.id;
  }
  return {};
}

void OverlayLayer::draw(raster::Batch& batch, float scale) const {
  if (!(scale > 0) || !std::isfinite(scale)) return;
  for (const auto& path : paths_) {
    const auto& f = features_[path.index];
    const auto pixel = [&](std::size_t i) {
      const auto p = path.points[i];
      return Point{(p.x - view_.origin.x) * scale, (p.y - view_.origin.y) * scale};
    };
    if (f.shape == Shape::marker) {
      batch.dot(pixel(0), detail::marker_radius * scale, {1, 1, 1});
      batch.dot(pixel(0), (detail::marker_radius - 2) * scale, f.color);
    } else if (f.shape == Shape::line) {
      for (std::size_t j = 1; j < path.points.size(); ++j)
        batch.line(pixel(j - 1), pixel(j), detail::line_width * scale, f.color);
    } else {
      for (const auto [a, b, c] : f.triangles)
        batch.triangle(pixel(a), pixel(b), pixel(c), f.color);
    }
  }
}

} // namespace cgpui::maps
