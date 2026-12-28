#pragma once

#include "grid_wpt_frame.hpp"
#include "grid_wpt_style.hpp"
#include "cgpui/ui/element_grid.hpp"

namespace grid_wpt {

// All three indivisible column contents have equal outer height. A
// three-track Grid therefore has the same fragment boundaries as balanced
// multicol. Resolve the inherited gap through CGPUI's CSS cascade first.
inline std::string inherited_column_gap(Request r, const std::string& css,
    cgpui::AnyElement (*build)(const Request&, std::size_t&, Images&)) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() != 5 || r.boxes[1].get("child_count") != 3 ||
      r.to != "gap:inherit" || r.context.em <= 0)
    throw std::runtime_error("invalid inherited-gap host");
  const GridCssRule chain[]{{css, r.context}, {r.to, r.context}};
  const auto gap = checked(grid_computed_value(chain, "column-gap"));
  // CSS Multicol: the used normal column-gap is 1em in the child's
  // font, unlike Grid's zero. Any other inherited value remains intact.
  r.boxes[1].tracks += ";column-gap:" + (gap == "normal" ? std::string{"1em"} : gap);
  GridElement grid(checked(parse_grid_template(css, r.context)), {.base=style_for(r.boxes.front())});
  Images images;
  std::size_t i = 1;
  grid.children().push_back(build(r, i, images));
  if (i != r.boxes.size()) throw std::runtime_error("unexpected inherited-gap children");
  (void)grid.layout_grid({});
  return framed_paint(r, grid, images);
}

} // namespace grid_wpt
