#pragma once

#include "grid_wpt_boxes.hpp"

namespace grid_wpt {

// Each assertion replays its preceding class changes on a single native
// item. The final CSSOM serialization comes only from that layout.
inline std::string item_tracks(const Request& r, cgpui::GridElement& root) {
  if (root.children().size() != 1 || r.to.empty() ||
      (r.property != "grid-template-columns" && r.property != "grid-template-rows"))
    throw std::runtime_error("expected one changing item and a track axis");
  auto& child = *root.children().front();
  std::istringstream changes(r.to);
  std::string css;
  cgpui::GridLayout layout;
  while (std::getline(changes, css, '\x1e')) {
    configure(child, r.boxes.at(1), checked(cgpui::parse_grid_placement(css, r.context)));
    layout = root.layout_grid({});
  }
  return (r.property == "grid-template-columns" ? layout.columns : layout.rows).resolved_css();
}

} // namespace grid_wpt
