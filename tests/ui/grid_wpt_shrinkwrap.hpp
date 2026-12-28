#pragma once

#include "grid_wpt_inline_line.hpp"
#include "grid_wpt_items.hpp"
#include "grid_wpt_paint.hpp"

namespace grid_wpt {

// Float auto widths are fit-content. Lay out both panels independently,
// including the fixed control, then paint at their actual margin advances.
inline std::string shrink_floats(const Request& r) {
  using namespace cgpui;
  if (r.boxes.size() != 9) throw std::runtime_error("expected two Grid floats");
  const auto available = r.boxes.front().get("available_width");
  Images images;
  PaintList list;
  float x = 0;
  for (std::size_t i = 1; i < r.boxes.size();) {
    const auto& frame = r.boxes.at(i);
    if (frame.get("child_count") != 3) throw std::runtime_error("expected three Ahem runs");
    auto child = build_item(r, i, images);
    auto* grid = dynamic_cast<GridElement*>(child.get());
    if (!grid || grid->grid_template().inline_sizing != GridSizing::fit_content)
      throw std::runtime_error("missing shrink-to-fit sizing");
    LayoutInput input;
    input.constraints.max_size.width = available - frame.get("ml") - frame.get("mr");
    const auto size = grid->layout_grid(input).box.size;
    if (!(size.width > 0 && size.height > 0))
      throw std::runtime_error("empty Grid float");
    grid->offset_layout({x + frame.get("ml"), frame.get("mt")});
    x += frame.get("ml") + size.width + frame.get("mr");
    if (x > available) throw std::runtime_error("wrapping Grid floats");
    grid->paint(list);
  }
  return paint_commands(list, images);
}

// A min-content block and its 100%-high child. Measure the sole Grid
// descendant, then restore its automatic width in the allocated wrapper.
inline std::string ratio_block(const Request& r, const std::string& css) {
  using namespace cgpui;
  if (r.boxes.size() != 3 || r.boxes[1].get("height_percent") != 100)
    throw std::runtime_error("invalid ratio wrapper");
  const auto& frame = r.boxes.front();
  const auto& grid = r.boxes.back();
  auto t = checked(parse_grid_template(css, r.context));
  auto node = std::make_unique<GridElement>(t, StyleState{.base=style_for(grid)});
  configure(*node, grid, checked(parse_grid_placement(grid.css, r.context)));
  auto probe = t;
  probe.inline_sizing = GridSizing::min_content;
  node->set_grid_template(probe);
  const float width = node->layout_grid({}).box.size.width;
  node->set_grid_template(t);
  Style middle;
  middle.preferred_size.height = frame.get("height");
  StyledElement host(style_for(frame), std::make_unique<StyledElement>(middle, std::move(node)));
  LayoutInput input;
  input.constraints.min_size.width = input.constraints.max_size.width = width;
  (void)host.layout(input);
  PaintList list;
  host.paint(list);
  return paint_commands(list, {});
}

inline std::string shrinkwrap(const Request& r, const std::string& css) {
  using namespace cgpui;
  if (r.kind != "reftest") throw std::runtime_error("expected a shrinkwrap diagram");
  if (r.property == "shrink-floats") return shrink_floats(r);
  if (r.property == "shrink-block") return ratio_block(r, css);
  const auto& b = r.boxes.front();
  GridElement root(checked(parse_grid_template(css, r.context)), {.base=style_for(b)});
  configure(root, b, checked(parse_grid_placement(b.css, r.context)));
  Images images;
  for (std::size_t i = 1; i < r.boxes.size();) root.children().push_back(build_item(r, i, images));
  LayoutInput input;
  auto& limits = input.constraints;
  limits.max_size.width = b.get("available_width", limits.max_size.width);
  if (r.property == "shrink-width") {
    if (r.boxes.size() != 3 || !(b.get("before") > b.get("after") && b.get("after") > 0))
      throw std::runtime_error("invalid width update");
    limits.min_size.width = limits.max_size.width = b.get("before");
    (void)root.layout_grid(input);
    limits.min_size.width = limits.max_size.width = b.get("after");
  } else if (r.property != "shrink-ratio" || !root.grid_placement().aspect_ratio || r.boxes.size() > 2) {
    throw std::runtime_error("expected a Grid container with an aspect ratio");
  }
  const auto layout = root.layout_grid(input);
  if (r.boxes.size() == 2 && (layout.rows.sizes.size() != 1 ||
      layout.rows.sizes.front() != layout.content.size.height))
    throw std::runtime_error("single stretched row does not fill the content box");
  if (root.grid_template().inline_sizing == GridSizing::inline_grid) align_inline_grid(root);
  return paint(root, images);
}

} // namespace grid_wpt
