#pragma once

#include "grid_wpt_lane_items.hpp"
#include "grid_wpt_paint.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"

namespace grid_wpt {

// Compare all border boxes, including occluded labels and the outline's
// actual containing box. The paired styles and inert text are checked
// separately; this is stronger than sampling only the visible viewport.
inline std::string lane_position_bounds(const cgpui::GridElement& root) {
  std::ostringstream out;
  out << std::setprecision(9);
  const auto visit = [&](auto&& self, const cgpui::Element& node) -> void {
    const auto [p, s] = node.layout_bounds().value();
    out << p.x << ' ' << p.y << ' ' << s.width << ' ' << s.height << ' ';
    if (const auto* box = dynamic_cast<const cgpui::StyledElement*>(&node))
      for (const auto& child : box->children()) self(self, *child);
  };
  visit(visit, root);
  return out.str();
}

// The two nested wrappers have fixed leading edges but no in-flow
// content. Their descendant uses a real GridPositioningHost anchor.
class LaneAnchor final : public cgpui::StyledElement, public cgpui::GridPositioningHost {
 public:
  explicit LaneAnchor(const Box& spec) : StyledElement(style_for(spec)),
      start_{spec.get("padding_left") + spec.get("extra_x"), spec.get("padding_top") + spec.get("extra_y")} {}

  std::optional<cgpui::Point> grid_static_position(const cgpui::Element&) const override { return start_; }
  cgpui::Point origin() const {
    auto p = layout_bounds().value().origin;
    return {p.x + start_.x, p.y + start_.y};
  }
 private:
  cgpui::Point start_;
};

inline void lane_position_flush(const Request& r, cgpui::GridElement& root, const std::vector<Box>& leaves) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  const bool rows = b.get("lane_rows") != 0;
  const auto axis = rows ? "height" : "width", cross = rows ? "width" : "height";
  GridLaneOptions options{!rows, b.get(axis), r.context.em};
  options.intrinsic = !b.values.contains(axis);
  if (b.values.contains(cross)) options.stacking_extent = b.get(cross);
  const float dx = b.get("bar_width"), dy = b.get("bar_height");
  if (dx || dy) {
    if (rows || !options.stacking_extent || dx <= 0 || dy <= 0 ||
        options.available <= dx || *options.stacking_extent <= dy)
      throw std::runtime_error("invalid forced scrollbar host");
    options.available -= dx;
    *options.stacking_extent -= dy;
  }
  std::vector<GridLaneBox> boxes;
  for (const auto& n : leaves) {
    if (!n.get("absolute")) boxes.push_back(measure_lane_item(r, n));
  }
  const auto& grid = root.grid_template();
  const auto result = checked(layout_grid_lane_boxes(grid, boxes, options));
  const auto& lanes = result.lanes;
  if (lanes.columns == rows) throw std::runtime_error("unexpected lane axis");
  const auto& edge = root.style().border_width;
  const auto& pad = root.style().padding;
  const Point start{edge.left + pad.left, edge.top + pad.top};
  Size size = rows ? Size{lanes.stacking_extent, lanes.grid_size} : Size{lanes.grid_size, lanes.stacking_extent};
  size.width += start.x + edge.right + pad.right + dx;
  size.height += start.y + edge.bottom + pad.bottom + dy;
  root.set_layout_bounds({{}, size});
  std::size_t i = 0;
  for (const auto& child : root.children()) {
    if (child->position() != Position::relative) continue;
    (void)checked(place_grid_lane_item(grid, lanes, i, *child, result.sizes.at(i), start));
    ++i;
  }
  for (const auto& child : root.children()) {
    if (const auto* host = dynamic_cast<const LaneAnchor*>(child.get())) {
      (void)checked(place_grid_lane_absolute(grid, lanes, *host->children().at(0), pad, start, host->origin()));
    } else if (child->position() != Position::relative) {
      if (b.get("query_min")) {
        const auto area = root.children().front()->layout_bounds().value();
        const bool match = area.size.height >= b.get("query_min");
        auto p = child->grid_placement();
        p.external_containing_block = match == bool(b.get("capture")) ? area :
            Rect{{}, {b.values.at("outer_w"), b.values.at("outer_h")}};
        child->set_grid_placement(std::move(p));
      }
      (void)checked(place_grid_lane_absolute(grid, lanes, *child, pad, start));
    }
  }
}

} // namespace grid_wpt
