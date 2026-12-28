#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/ui/grid_lane_image.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>

namespace grid_wpt {

inline std::string lane_image_rect(const Request& r, const cgpui::GridTemplate& grid,
                                    cgpui::GridLaneOptions options) {
  using namespace cgpui;
  const float target = r.boxes.front().get("lane_image");
  if (target < 1 || target >= r.boxes.size() || target != std::floor(target))
    throw std::runtime_error("missing lane image target");
  std::vector<GridLaneImage> images;
  for (std::size_t i = 1; i < r.boxes.size(); ++i) {
    const auto& n = r.boxes[i];
    const Size natural{n.get("image_width"), n.get("image_height")};
    if (!(natural.width > 0 && natural.height > 0))
      throw std::runtime_error("missing lane PNG dimensions");
    images.push_back({checked(parse_grid_placement(n.css, r.context)), {.logical_size=natural}});
  }
  const auto result = checked(layout_grid_lane_images(grid, images, options));
  const auto size = result.sizes.at(static_cast<std::size_t>(target) - 1);
  if (!(size.height > 0)) throw std::runtime_error("undefined image aspect ratio");
  std::ostringstream out;
  out << std::setprecision(std::numeric_limits<double>::max_digits10)
      << size.width << ' ' << size.height;
  return out.str();
}

inline std::string lane_probe(const Request& r, const std::string& css) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  const bool columns = !b.get("lane_rows");
  const auto* axis = columns ? "width" : "height";
  const auto* cross = columns ? "height" : "width";
  const bool floating = b.values.contains("float_room");
  if (r.kind != "resolved" || b.values.contains(axis) == floating || r.boxes.size() > 129 ||
      (floating && (!columns || !b.values.contains("max_width"))))
    throw std::runtime_error("unsupported auto-repeat lane host");

  auto grid = checked(parse_grid_template(css, r.context));
  GridLaneOptions options{.columns=columns, .available=b.get(axis)};
  if (b.values.contains(cross)) options.stacking_extent = b.get(cross);
  if (r.property == "rect-ratio" && !floating) return lane_image_rect(r, grid, options);
  if (r.property != (columns ? "grid-template-columns" : "grid-template-rows") &&
      !(columns && r.property == "offsetWidth"))
    throw std::runtime_error("unsupported lane probe property");

  std::vector<GridLaneBox> items;
  for (std::size_t i = 1; i < r.boxes.size(); ++i) {
    const auto& n = r.boxes[i];
    const Size fixed{n.get("block_width"), n.get("block_height")};
    items.push_back({checked(parse_grid_placement(n.css, r.context)), fixed, fixed});
  }
  if (floating) {
    // A single auto-width child of a float: measure the intrinsic limits
    // first, then lay it out again with its parent's shrink-to-fit width.
    options.maximum = b.get("max_width");
    const auto intrinsic = [&](GridSizing sizing) {
      auto copy = grid;
      copy.inline_sizing = sizing;
      auto probe = options;
      probe.intrinsic = true;
      return checked(layout_grid_lane_boxes(copy, items, probe)).lanes.grid_size;
    };
    const auto minimum = intrinsic(GridSizing::min_content);
    const auto maximum = intrinsic(GridSizing::max_content);
    options.available = std::max(minimum, std::min(b.get("float_room"), maximum));
  }
  const auto result = checked(layout_grid_lane_boxes(grid, items, options));
  if (r.property == "offsetWidth")
    return std::to_string(std::lround(result.lanes.grid_size));
  return result.lanes.tracks.resolved_css();
}

} // namespace grid_wpt
