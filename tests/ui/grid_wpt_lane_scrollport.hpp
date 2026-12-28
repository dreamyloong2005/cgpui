#pragma once

#include "grid_wpt_scrollport_paint.hpp"
#include "grid_wpt_lanes_measurement.hpp"
#include "cgpui/ui/grid_lane_scrollport.hpp"

namespace grid_wpt {

// Only independent fixed boxes. The reference is an ordinary Grid, or
// a plain block containing a single invisible fixed spacer. Neither uses
// lane placement, lane overflow or the test's computed gutter selection.
inline std::string scrollport_paint(const Request& r, const std::string& css) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  const Size extent{b.values.at("width"), b.values.at("height")};
  const Size gutters{b.values.at("bar_width"), b.values.at("bar_height")};
  const auto root = style_for(b);
  const auto& p = root.padding;
  if (r.kind != "reftest" || r.boxes.size() > 33 || extent.width <= gutters.width ||
      extent.height <= gutters.height || gutters.width <= 0 || gutters.height <= 0)
    throw std::runtime_error("invalid scrollport fixture");
  const auto grid = checked(parse_grid_template(css, r.context));
  std::vector<Size> sizes;
  std::vector<GridLaneItem> items;
  const bool cols = !b.get("lane_rows");
  for (std::size_t i = 1; i < r.boxes.size(); ++i) {
    const auto& n = r.boxes[i];
    const Size size{n.values.at("width") + lane_dx(n), n.values.at("height") + lane_dy(n)};
    sizes.push_back(size);
    const float axis = cols ? size.width : size.height;
    items.push_back({checked(parse_grid_placement(n.css, r.context)), axis, axis, axis,
                     cols ? size.height : size.width});
  }
  if (r.context.profile == GridCssProfile::lanes) {
    const auto port = checked(layout_grid_lane_scrollport(grid, items, sizes, extent, p, gutters));
    return scrollport_commands(r, port.client, port.scroll, port.boxes);
  }

  Size used{};
  for (int pass = 0; pass < 3; ++pass) {
    const Size inner{extent.width - used.width, extent.height - used.height};
    const Size client{inner.width + p.left + p.right, inner.height + p.top + p.bottom};
    Size scroll{};
    std::vector<Rect> boxes;
    if (b.get("block_spacer")) {
      if (sizes.size() != 1) throw std::runtime_error("expected a single spacer");
      boxes.push_back({{}, sizes.front()});
      scroll = {std::max(sizes.front().width, client.width), std::max(sizes.front().height, client.height)};
    } else {
      Style style;
      style.padding = p;
      style.preferred_size = inner;
      GridElement reference(grid, {.base=style});
      for (std::size_t i = 1; i < r.boxes.size(); ++i) {
        auto child = std::make_unique<StyledElement>(style_for(r.boxes[i]));
        configure(*child, r.boxes[i], items[i-1].placement);
        reference.children().push_back(std::move(child));
      }
      const auto result = reference.layout_grid({});
      scroll = result.scroll_size;
      for (const auto& child : reference.children()) {
        auto rect = child->layout_bounds().value();
        rect.origin.x -= p.left;
        rect.origin.y -= p.top;
        boxes.push_back(rect);
      }
    }
    const Size need{scroll.height > client.height ? gutters.width : 0,
                    scroll.width > client.width ? gutters.height : 0};
    if (need.width == used.width && need.height == used.height)
      return scrollport_commands(r, client, scroll, boxes);
    used = need;
  }
  throw std::runtime_error("unstable reference scrollport");
}

} // namespace grid_wpt
