#include "cgpui/maps/camera.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::maps {

std::vector<TilePlacement> MapCamera::tiles(unsigned overscan) const {
  std::vector<TilePlacement> result;
  const auto [width, height] = bounds_.size;
  if (!width) return result;

  const auto z = static_cast<unsigned>(std::floor(zoom_));
  const int count = 1 << z;
  const auto side = world_width() / count;
  const auto center_x = x_ * count, center_y = y_ * count;
  const auto half_w = width * 0.5 / side, half_h = height * 0.5 / side;
  // Keep signed, unwrapped column numbers for placement. Only the lookup
  // key wraps, so copies of a tile never share their window coordinates.
  const auto margin = static_cast<int>(std::min(overscan, 4U));
  const auto left = static_cast<int>(std::floor(center_x - half_w)) - margin;
  const auto right = static_cast<int>(std::ceil(center_x + half_w)) + margin;
  const auto top = std::max(0, static_cast<int>(std::floor(center_y - half_h)) - margin);
  const auto bottom = std::min(count, static_cast<int>(std::ceil(center_y + half_h)) + margin);
  // At most 48 tile widths plus one partial tile and two margins per axis.
  result.reserve(static_cast<std::size_t>((right - left) * (bottom - top)));
  const auto [x, y] = bounds_.origin;
  const auto edge_x = [&](int col) {
    return static_cast<float>(x + width * 0.5 + (col - center_x) * side);
  };
  const auto edge_y = [&](int row) {
    return static_cast<float>(y + height * 0.5 + (row - center_y) * side);
  };
  for (int row = top; row < bottom; ++row) {
    const float y0 = edge_y(row), y1 = edge_y(row + 1);
    for (int col = left; col < right; ++col) {
      const float x0 = edge_x(col), x1 = edge_x(col + 1);
      const bool visible = x0 < x + width && x1 > x && y0 < y + height && y1 > y;
      if (!visible && !margin) continue;
      const auto wrapped = static_cast<unsigned>((col % count + count) % count);
      result.push_back({{z, wrapped, static_cast<unsigned>(row)},
                        {{x0, y0}, {x1 - x0, y1 - y0}}, visible});
    }
  }
  return result;
}

} // namespace cgpui::maps
