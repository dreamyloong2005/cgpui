#include "cgpui/maps/overlay.hpp"
#include "camera_internal.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <utility>

namespace cgpui::maps {
namespace {
using Vertex = std::array<double, 2>;
using Triangle = std::array<std::size_t, 3>;

double cross(Vertex a, Vertex b, Vertex c) {
  return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
}

bool intersects(Vertex a, Vertex b, Vertex c, Vertex d) {
  for (int axis : {0, 1}) {
    if (std::max(a[axis], b[axis]) < std::min(c[axis], d[axis]) ||
        std::max(c[axis], d[axis]) < std::min(a[axis], b[axis])) return false;
  }
  return cross(a, b, c) * cross(a, b, d) <= 0 && cross(c, d, a) * cross(c, d, b) <= 0;
}

// Validate once in continuous Mercator space. Camera changes only translate
// and uniformly scale these vertices, so the triangulation remains valid.
bool triangulate(std::span<const Vertex> p, std::vector<Triangle>& triangles) {
  const auto n = p.size();
  if (n < 3 || n > 256 || std::abs(p.front()[0] - p.back()[0]) > 0.5) return false;
  double area = 0;
  for (std::size_t i = 0; i < n; ++i) {
    const auto next = (i + 1) % n;
    area += cross(p[0], p[i], p[next]);
    for (auto j = i + 2; j < n; ++j) {
      if ((j + 1) % n == i) continue;
      if (intersects(p[i], p[next], p[j], p[(j + 1) % n])) return false;
    }
  }
  if (!area) return false;
  std::vector<std::size_t> ring(n);
  std::iota(ring.begin(), ring.end(), 0);
  if (area < 0) std::ranges::reverse(ring);
  while (ring.size() >= 3) {
    const auto count = ring.size();
    for (std::size_t j = 0; j < count; ++j) {
      const auto a = ring[(j + count - 1) % count], b = ring[j], c = ring[(j + 1) % count];
      const auto turn = cross(p[a], p[b], p[c]);
      if (turn < 0) continue;
      if (turn > 0) {
        const auto inside = [&](std::size_t k) {
          return k != a && k != b && k != c && cross(p[a], p[b], p[k]) >= 0 &&
                 cross(p[b], p[c], p[k]) >= 0 && cross(p[c], p[a], p[k]) >= 0;
        };
        if (std::ranges::any_of(ring, inside)) continue;
        triangles.push_back({a, b, c});
      }
      ring.erase(ring.begin() + j);
      break;
    }
    if (ring.size() == count) return false;
  }
  return !triangles.empty();
}
} // namespace

bool OverlayLayer::add(Feature feature) {
  const auto [r, g, b, a] = feature.color;
  if (!feature.id || !std::isfinite(r) || !std::isfinite(g) || !std::isfinite(b) ||
      !std::isfinite(a) || a <= 0 || feature.points.empty() ||
      std::ranges::find(features_, feature.id, &Stored::id) != features_.end()) return false;
  Stored item{feature.id, feature.shape, std::move(feature.name), feature.color, {}, {}};
  auto& points = item.points;
  for (const auto [lon, lat] : feature.points) {
    if (!std::isfinite(lon) || !std::isfinite(lat)) return false;
    auto x = detail::mercator_x(lon);
    if (!points.empty()) x += std::round(points.back()[0] - x);
    const Vertex p{x, detail::mercator_y(lat)};
    if (points.empty() || p != points.back()) points.push_back(p);
  }
  const auto [left, right] = std::ranges::minmax(points, {}, [](Vertex p) { return p[0]; });
  if (right[0] - left[0] > 1) return false;
  switch (feature.shape) {
    case Shape::marker:
      if (feature.points.size() != 1) return false;
      break;
    case Shape::line:
      if (points.size() < 2) return false;
      break;
    case Shape::region:
      if (points.front() == points.back()) points.pop_back();
      if (!triangulate(points, item.triangles)) return false;
      break;
    default: return false;
  }
  features_.push_back(std::move(item));
  paths_.clear();
  visible_.clear();
  labels_.clear();
  return true;
}

} // namespace cgpui::maps
