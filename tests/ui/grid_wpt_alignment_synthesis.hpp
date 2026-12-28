#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_paint.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

namespace grid_wpt {

// A single nonwrapping horizontal Ahem line: an X marker and four
// inline grids. A max-content row with baseline-aligned atomic boxes
// and a one-em column gap implements these line-box constraints.
inline std::string synthesis_group(const Request& r, const std::string& source) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() != 10 || !r.boxes[1].values.contains("glyph_r"))
    throw std::runtime_error("incomplete synthesis line");
  GridElement group(checked(parse_grid_template(source, r.context)));
  Images images;
  std::size_t i = 1;
  group.children().push_back(build_item(r, i, images));
  while (i < r.boxes.size()) {
    const auto& outer = r.boxes.at(i++);
    if (outer.get("child_count") != 1)
      throw std::runtime_error("expected a single empty child");
    auto grid = std::make_unique<GridElement>(checked(parse_grid_template(outer.tracks, r.context)),
                                              StyleState{.base=style_for(outer)});
    configure(*grid, outer, checked(parse_grid_placement(outer.css, r.context)));
    const auto& item = r.boxes.at(i);
    if (item.get("empty_flex")) {
      auto flex = std::make_unique<FlexElement>(FlexDirection::row);
      flex->set_box_style(style_for(item));
      configure(*flex, item, checked(parse_grid_placement(item.css, r.context)));
      grid->children().push_back(std::move(flex));
      ++i;
    } else {
      grid->children().push_back(build_item(r, i, images));
    }
    group.children().push_back(std::move(grid));
  }
  const auto size = group.layout({}).size;
  if (!(size.width <= 784 && size.height <= 584))
    throw std::runtime_error("synthesis group may wrap or clip");
  return paint(group, images);
}

} // namespace grid_wpt
