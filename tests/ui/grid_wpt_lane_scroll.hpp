#pragma once

#include "grid_wpt_lane_scroll_tree.hpp"

#include <cmath>
#include <iomanip>

namespace grid_wpt::lane_scroll_detail {

// Classic, non-overlay horizontal scrollbar host for these fixed-row
// subgrids. A width write always starts from the no-scrollbar state.
inline float flush(const Tree& t, float scrollbar, std::ostream* out = nullptr) {
  const auto& outer = *t.grids[1];
  const auto& middle = *t.grids[2];
  const auto& inner = *t.grids[3];
  const auto style = middle.resolved_style({}, {});
  const auto width = style.preferred_size.width;
  const auto pad = style.padding;
  const auto client_width = width + pad.left + pad.right;
  const auto border_width = client_width + style.border_width.left + style.border_width.right;
  const auto edges = Tree::insets(outer.resolved_style({}, {}));
  const GridLaneItem first[]{{.placement = outer.grid_placement(),
                              .stacking_size = border_width + edges.left + edges.right}};
  const auto& root = t.root.grid_template();
  const auto base = checked(layout_grid_lanes(root, first, {
      .columns = false, .intrinsic = true, .stacking_extent = t.root.style().preferred_size.width}));
  const auto frame = Tree::insets(t.root.resolved_style({}, {}));
  t.root.set_layout_bounds({{}, {base.stacking_extent + frame.left + frame.right,
                                 base.grid_size + frame.top + frame.bottom}});
  auto outer_box = checked(grid_lane_margin_box(root, base, 0, outer.grid_placement(),
                                                {first[0].stacking_size, base.areas.at(0).grid_size}));
  outer_box.origin.x += frame.left;
  outer_box.origin.y += frame.top;
  outer.set_layout_bounds(outer_box);
  const GridLaneItem second[]{{.placement = middle.grid_placement(), .stacking_size = border_width}};
  const auto& parent = outer.grid_template();
  const auto inherited = checked(layout_inherited_grid_lanes(root, base, 0, parent, second, edges,
      {.columns = false, .stacking_extent = border_width}));
  auto rect = checked(grid_lane_margin_box(parent, inherited, 0, middle.grid_placement(),
                                           {border_width, inherited.areas.at(0).grid_size}));
  rect.origin.x += outer_box.origin.x + edges.left;
  rect.origin.y += outer_box.origin.y + edges.top;
  middle.set_layout_bounds(rect);
  const auto& grid = middle.grid_template();
  float bar = 0;
  for (int pass = 0; pass < 2; ++pass) {
    const auto measure = [&](float stack) {
      const GridLaneItem item[]{{.placement = inner.grid_placement(), .stacking_size = stack}};
      return checked(layout_inherited_grid_lanes(parent, inherited, 0, grid, item,
          Tree::insets(style, bar), {.columns = false, .stacking_extent = width}));
    };
    const auto content = t.place_items(measure(0));
    const auto lanes = measure(content.width);
    if (lanes.areas.at(0).grid_size != content.height) throw std::runtime_error("unstable inner row span");
    const Rect boxes[]{checked(grid_lane_margin_box(grid, lanes, 0, inner.grid_placement(), content))};
    auto box = boxes[0];
    box.origin.x += rect.origin.x + Tree::insets(style).left;
    box.origin.y += rect.origin.y + Tree::insets(style).top;
    inner.set_layout_bounds({.size = box.size});
    inner.place_layout(box);
    const auto scroll = grid_lane_scroll_size(grid, lanes, pad, boxes);
    const float client = lanes.grid_size + pad.top + pad.bottom;
    if (scroll.height > client) throw std::runtime_error("unexpected vertical lane overflow");
    const float required = scroll.width > client_width ? scrollbar : 0;
    if (required != bar) {
      bar = required;
      continue;
    }
    if (out) {
      const auto h = middle.layout_bounds().value().size.height;
      const auto leaf = t.leaf(0).layout_bounds().value().size;
      *out << ' ' << h << ' ' << std::lround(h) << ' ' << std::lround(client)
           << ' ' << leaf.height << ' ' << leaf.width << ' ' << scroll.width << ' ' << client_width;
    }
    return bar;
  }
  throw std::runtime_error("unstable lane scrollbar");
}

} // namespace grid_wpt::lane_scroll_detail

namespace grid_wpt {

inline std::string lane_scroll(const Request& r) {
  lane_scroll_detail::Tree tree(r);
  const auto bar = r.boxes.front().get("scrollbar_height");
  if (!(bar > 0)) throw std::runtime_error("missing authored scrollbar height");
  std::istringstream stream(r.to);
  std::ostringstream out;
  out << std::setprecision(9);
  bool reset = false;
  int frames = 0;
  std::string op;
  while (std::getline(stream, op, '\x1e')) {
    if (!reset && frames && op == "reset") {
      tree.reset(r);
      reset = true;
      continue;
    }
    if (!op.starts_with("width:")) throw std::runtime_error("unknown scrollbar mutation");
    const auto width = std::stof(op.substr(6));
    if (!(width >= 0 && std::isfinite(width))) throw std::runtime_error("invalid overflow width");
    auto& target = tree.leaf(2);
    target.set_inline_style({.preferred_size = cgpui::Size{width, 0}});
    if (frames++) out << ' ';
    out << reset << ' ' << target.resolved_style({}, {}).preferred_size.width;
    lane_scroll_detail::flush(tree, bar, &out);
    reset = false;
  }
  if (reset || frames < 2) throw std::runtime_error("incomplete scrollbar mutations");
  return out.str();
}

} // namespace grid_wpt
