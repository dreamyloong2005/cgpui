#pragma once

#include "grid_wpt_items.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"
#include "cgpui/ui/grid_lane_inheritance.hpp"

namespace grid_wpt::lane_scroll_detail {
using namespace cgpui;

// One root, three row subgrids and three empty blocks. All style writes
// target the original elements. Only the lane measurements are transient.
struct Tree {
  GridElement root;
  GridElement* grids[4];

  explicit Tree(const Request& r)
      : root(checked(parse_grid_template(r.css, r.context)), {.base = style_for(r.boxes.front())}) {
    if (r.context.profile != GridCssProfile::lanes || r.boxes.size() != 7 ||
        !r.boxes[2].get("scrollable_x") || !r.boxes[2].get("scrollable_y"))
      throw std::runtime_error("expected a nested row lane scroller");
    Images images;
    std::size_t index = 1;
    root.children().push_back(build_item(r, index, images));
    grids[0] = &root;
    for (int i = 1; i < 4; ++i) {
      grids[i] = dynamic_cast<GridElement*>(grids[i-1]->child());
      if (!grids[i] || grids[i-1]->children().size() != 1 || !grids[i]->grid_template().subgrid_rows)
        throw std::runtime_error("expected a single row subgrid");
    }
    if (index != r.boxes.size() || grids[3]->children().size() != 3 ||
        !leaf(0).grid_placement().aspect_ratio || !leaf(2).grid_placement().zeros.height)
      throw std::runtime_error("expected ratio, marker and zero-height overflow items");
  }

  StyledElement& leaf(int i) const {
    return dynamic_cast<StyledElement&>(*grids[3]->children().at(i));
  }

  void reset(const Request& r) {
    for (int i = 0; i < 4; ++i) {
      grids[i]->set_inline_style({.padding = EdgeSizes{}, .border_width = EdgeSizes{}});
      const auto& css = i ? r.boxes[i].tracks : r.css;
      grids[i]->set_grid_template(checked(parse_grid_template(css + ";row-gap:normal", r.context)));
    }
  }

  static EdgeSizes insets(const Style& s, float scrollbar = 0) {
    const auto p = s.padding, b = s.border_width;
    return {p.top + b.top, p.right + b.right, p.bottom + b.bottom + scrollbar, p.left + b.left};
  }

  // First measure the shared row available to the aspect-ratio item.
  // Its transferred width affects the stack, not these definite rows.
  Size place_items(const GridLaneLayout& middle) const {
    const auto& grid = grids[3]->grid_template();
    const auto edges = insets(grids[3]->resolved_style({}, {}));
    GridLaneItem items[3];
    for (int i = 0; i < 3; ++i) {
      items[i].placement = leaf(i).grid_placement();
      items[i].stacking_size = leaf(i).resolved_style({}, {}).preferred_size.width;
    }
    const auto measure = [&] {
      return checked(layout_inherited_grid_lanes(grids[2]->grid_template(), middle, 0, grid,
                                                 items, edges, {.columns = false}));
    };
    const auto ratio = items[0].placement.aspect_ratio.value();
    if (!(ratio.width > 0 && ratio.height > 0)) throw std::runtime_error("invalid lane item ratio");
    const float height = measure().areas.at(0).grid_size;
    items[0].stacking_size = height * ratio.width / ratio.height;
    const auto result = measure();
    if (height != result.areas.at(0).grid_size) throw std::runtime_error("unstable shared row");
    for (int i = 0; i < 3; ++i) {
      const float h = items[i].placement.zeros.height ? 0 : result.areas.at(i).grid_size;
      const Size size{items[i].stacking_size, h};
      (void)leaf(i).layout({.constraints = {size, size}});
      auto rect = checked(grid_lane_margin_box(grid, result, i, items[i].placement,
                                                leaf(i).layout_bounds().value().size));
      rect.origin.x += edges.left;
      rect.origin.y += edges.top;
      leaf(i).place_layout(rect);
    }
    return {result.stacking_size + edges.left + edges.right, result.grid_size + edges.top + edges.bottom};
  }
};

} // namespace grid_wpt::lane_scroll_detail
