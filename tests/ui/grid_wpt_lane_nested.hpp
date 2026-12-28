#pragma once

#include "grid_wpt_lanes_measurement.hpp"
#include "grid_wpt_lane_units.hpp"
#include "grid_wpt_style.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"
#include "cgpui/ui/grid_lane_inheritance.hpp"

namespace grid_wpt {

inline float nested_lane_margin(const cgpui::GridPlacement& p, const cgpui::GridLaneLayout& parent) {
  const auto& top = p.margin.top;
  return top ? top->pixels + parent.stacking_extent * top->percent / 100 : 0;
}

// Out-of-flow descendants do not participate in packing. A positioned
// nested Grid uses its own inherited lines; otherwise its parent is the
// positioning context. Both cases use actual post-layout padding edges.
inline void place_lane_absolute(const cgpui::GridElement& owner, const cgpui::GridLaneLayout& lanes,
                                cgpui::Element& child) {
  using namespace cgpui;
  const auto& s = owner.style();
  const auto& p = child.grid_placement();
  const auto& inset = dynamic_cast<const StyledElement&>(child).style();
  if (!lanes.columns || child.position() != Position::absolute || !p.explicit_insets.left ||
      !p.explicit_insets.right || !p.explicit_insets.top || p.explicit_insets.bottom ||
      inset.inset.left || inset.inset.right || inset.preferred_size.height <= 0)
    throw std::runtime_error("unexpected absolute column subgrid descendant");
  auto area = checked(grid_lane_containing_block(owner.grid_template(), lanes, p, s.padding));
  area.origin.x += s.border_width.left + s.padding.left;
  area.origin.y += s.border_width.top + s.padding.top + inset.inset.top;
  area.size.height = inset.preferred_size.height;
  (void)child.layout({.constraints={area.size, area.size}});
  child.place_layout(area);
}

// Physical dimensions are independent of a nested container's writing
// mode. Only the shared grid axis is guaranteed to have a definite size.
struct NestedLaneItems {
  bool columns;
  std::vector<cgpui::GridLaneItem> items;
  std::vector<cgpui::GridLaneSubgrid> shared;
  std::vector<cgpui::Size> sizes;
  std::vector<Box> leaves;

  void add(cgpui::Element& child, const Box& root, Box leaf) {
    using namespace cgpui;
    const auto& placement = child.grid_placement();
    if (leaf.get("paint_label")) measure_paint_label(leaf);
    if (leaf.values.contains("child_count")) {
      if (root.get("lane_project"))
        shared.push_back({items.size(), dynamic_cast<const GridElement&>(child)});
      items.push_back({placement});
    } else {
      items.push_back(lane_contribution(root, leaf, placement, columns));
    }
    leaves.push_back(std::move(leaf));
    sizes.emplace_back();
  }

  cgpui::Size leaf(std::size_t i, float breadth) const {
    const auto& n = leaves[i];
    const auto& item = items[i];
    if (const auto& ratio = item.placement.aspect_ratio)
      return columns ? cgpui::Size{breadth, breadth * ratio->height / ratio->width}
                     : cgpui::Size{breadth * ratio->width / ratio->height, breadth};
    if (columns) {
      const float dx = lane_dx(n);
      const float w = n.values.contains("width") ? n.get("width") + dx : std::max(breadth, dx);
      return {w, lane_block(n, w)};
    }
    const float dy = lane_dy(n);
    const float h = n.values.contains("height") ? n.get("height") + dy : std::max(breadth, dy);
    return {item.stacking_size, h};
  }

  void place(cgpui::GridElement& root, const cgpui::GridLaneLayout& lanes, cgpui::EdgeSizes inset) const {
    using namespace cgpui;
    const auto& grid = root.grid_template();
    for (std::size_t i = 0; i < items.size(); ++i) {
      auto& child = *root.children()[i];
      if (auto* nested = dynamic_cast<GridElement*>(&child)) {
        auto rect = checked(grid_lane_margin_box(grid, lanes, i, items[i].placement, sizes[i]));
        const float margin = nested_lane_margin(items[i].placement, lanes);
        rect.origin.y += margin;
        rect.size.height -= margin;
        nested->place_layout(rect);
      } else {
        (void)checked(place_grid_lane_item(grid, lanes, i, child, sizes[i]));
      }
      child.offset_layout({inset.left, inset.top});
      if (leaves[i].get("lane_outer_abs"))
        place_lane_absolute(root, lanes, *dynamic_cast<GridElement&>(child).children().at(0));
    }
  }
};

} // namespace grid_wpt
