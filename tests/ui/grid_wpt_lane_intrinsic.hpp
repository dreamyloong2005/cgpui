#pragma once

#include "grid_wpt_lane_nested.hpp"

namespace grid_wpt {

// A nested lane's stacking contribution is unknowable until its actual
// inherited tracks and any ordinary Grid's standalone axis are known.
struct IntrinsicLanes {
  const Request& r;
  bool columns;
  std::vector<std::size_t> next;

  explicit IntrinsicLanes(const Request& request)
      : r(request), columns(!request.boxes.front().get("lane_rows")), next(r.boxes.size()) {
    for (std::size_t i = next.size(); i-- > 1;) {
      auto j = i + 1;
      for (int k = 0; k < r.boxes[i].get("child_count"); ++k) j = next.at(j);
      next[i] = j;
    }
  }

  cgpui::Size measure(cgpui::GridElement& root, std::size_t index, cgpui::GridLaneOptions options,
      const cgpui::GridTemplate* parent = nullptr, const cgpui::GridLaneLayout* snapshot = nullptr,
      std::size_t slot = 0) const {
    using namespace cgpui;
    const auto& grid = root.grid_template();
    const auto& s = root.style();
    const auto& p = s.padding;
    const auto& b = s.border_width;
    const EdgeSizes inset{p.top+b.top, p.right+b.right, p.bottom+b.bottom, p.left+b.left};
    auto outer = inset;
    const float margin = snapshot ? nested_lane_margin(root.grid_placement(), *snapshot) : 0;
    outer.top += margin;
    NestedLaneItems inputs{columns};
    const auto& request = r.boxes[index];
    std::size_t j = index + 1;
    for (const auto& child : root.children()) {
      if (request.get("lane_local_abs") || request.get("lane_outer_abs")) {
        if (root.children().size() != 1 || child->position() != Position::absolute)
          throw std::runtime_error("expected one absolute child");
        break;
      }
      inputs.add(*child, request, r.boxes.at(j));
      j = next.at(j);
    }
    auto& items = inputs.items;
    auto& sizes = inputs.sizes;
    for (std::size_t pass = 0; pass <= items.size(); ++pass) {
      const auto lanes = !inputs.shared.empty() ?
          checked(layout_grid_lane_subgrids(grid, items, options, inputs.shared)).lanes :
          checked(snapshot ? layout_inherited_grid_lanes(*parent, *snapshot, slot, grid, items, outer, options)
                           : layout_grid_lanes(grid, items, options));
      if (columns != (lanes.columns == (grid.writing_mode == GridWritingMode::horizontal_tb)))
        throw std::runtime_error("expected the same shared physical axis");
      bool changed = false;
      j = index + 1;
      for (std::size_t i = 0; i < items.size(); ++i, j = next.at(j)) {
        auto* nested = dynamic_cast<GridElement*>(root.children()[i].get());
        if (!nested) {
          sizes[i] = inputs.leaf(i, lanes.areas.at(i).grid_size);
        } else if (r.boxes[j].get("lane_inherited")) {
          GridLaneOptions inner;
          const auto key = columns ? "height" : "width";
          if (r.boxes[j].values.contains(key)) inner.stacking_extent = r.boxes[j].get(key);
          sizes[i] = measure(*nested, j, inner, &grid, &lanes, i);
        } else {
          LayoutInput input;
          if (!columns && options.stacking_extent) input.constraints.max_size.width = *options.stacking_extent;
          sizes[i] = checked(layout_grid_lane_subgrid_child(grid, lanes, {i, *nested, input})).box.size;
        }
        const float stack = columns ? sizes[i].height : sizes[i].width;
        changed |= items[i].stacking_size != stack;
        items[i].stacking_size = stack;
      }
      if (changed) continue;
      const Size size{(columns ? lanes.grid_size : lanes.stacking_extent) + inset.left + inset.right,
                      (columns ? lanes.stacking_extent : lanes.grid_size) + outer.top + outer.bottom};
      if (r.boxes[index].get("lane_shrink_wrap") && size.width > r.boxes[index].get("available_width"))
        throw std::runtime_error("shrinking inline lane container");
      root.set_layout_bounds({.size={size.width, size.height - margin}});
      inputs.place(root, lanes, inset);
      if (request.get("lane_local_abs")) place_lane_absolute(root, lanes, *root.children().at(0));
      return size;
    }
    throw std::runtime_error("standalone lane contributions did not converge");
  }
};

} // namespace grid_wpt
