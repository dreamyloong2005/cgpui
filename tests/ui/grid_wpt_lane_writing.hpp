#pragma once

#include "cgpui/ui/grid_lane_containment.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"
#include "grid_wpt_frame.hpp"
#include "grid_wpt_lanes_measurement.hpp"
#include "grid_wpt_style.hpp"

namespace grid_wpt {

// A max-content frame around one decorated, size-contained block. Each
// side uses its own writing mode, text, decorations and physical lengths.
inline std::string lane_writing_frame(const Request& r, const std::string& css) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.property != "lane-frame" || r.boxes.size() != 3 ||
      !r.boxes.back().get("paint_label"))
    throw std::runtime_error("expected a contained line frame");
  const auto& b = r.boxes[1];
  auto run = r.boxes.back();
  measure_paint_label(run);
  if (run.values.contains("word_1")) throw std::runtime_error("expected an unbreakable line");
  const bool vertical = run.get("vertical") != 0;
  auto line = std::make_unique<AhemBox>(run, style_for(run));
  const auto style = style_for(b);
  const auto& p = style.padding;
  const auto& e = style.border_width;
  const Point origin{e.left + p.left, e.top + p.top};
  Size content;
  std::unique_ptr<StyledElement> box;
  if (r.boxes.front().get("fixed_reference")) {
    // Plain block line, no lane contribution or Grid positioning.
    if (!css.empty() || !(b.get("width") > 0 && b.get("height") > 0))
      throw std::runtime_error("expected a fixed-size block reference");
    box = std::make_unique<StyledElement>(style);
    content = {b.get("width"), b.get("height")};
    (void)line->layout({.constraints = {content, content}});
    line->place_layout({origin, content});
  } else {
    const auto grid = checked(parse_grid_template(css, r.context));
    if (!grid.lanes || grid.lanes->display != GridLaneDisplay::block ||
        (grid.writing_mode != GridWritingMode::horizontal_tb) != vertical ||
        (grid.writing_mode == GridWritingMode::vertical_rl) != bool(run.get("vertical_rl")) ||
        !(b.get("inner_width") > 0 && b.get("inner_height") > 0))
      throw std::runtime_error("expected a contained block with matching writing mode");
    box = std::make_unique<GridElement>(grid, StyleState{.base=style});
    const auto item = lane_contribution(b, run, {}, !vertical);
    const auto layout = checked(layout_size_contained_grid_lanes(grid, {&item, 1}, {.intrinsic=true},
                                {.width=b.get("inner_width"), .height=b.get("inner_height")}));
    if (!layout.columns) throw std::runtime_error("expected column lanes");
    const auto& a = layout.areas.at(0);
    content = {layout.grid_size, layout.stacking_extent};
    Size size{a.grid_size, a.stacking_size};
    if (vertical) {
      std::swap(content.width, content.height);
      std::swap(size.width, size.height);
    }
    (void)checked(place_grid_lane_item(grid, layout, 0, *line, size, origin));
  }
  box->children().push_back(std::move(line));
  const Size border{content.width + origin.x + p.right + e.right,
                    content.height + origin.y + p.bottom + e.bottom};
  GridElement frame(GridTemplate::css(), {.base=style_for(r.boxes.front())});
  const auto& edge = frame.style().border_width;
  box->place_layout({{edge.left, edge.top}, border});
  frame.children().push_back(std::move(box));
  frame.place_layout({{}, {border.width + edge.left + edge.right, border.height + edge.top + edge.bottom}});
  return framed_paint(r, frame, {});
}

} // namespace grid_wpt
