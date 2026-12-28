#pragma once

#include "grid_wpt_boxes.hpp"
#include "grid_wpt_item_tracks.hpp"
#include "grid_wpt_mutations.hpp"
#include "grid_wpt_relayout_inline.hpp"
#include "grid_wpt_relayout_query.hpp"
#include "grid_wpt_relayout_scroll.hpp"
#include "grid_wpt_relayout_text.hpp"
#include "grid_wpt_lane_viewport.hpp"
#include "grid_wpt_lane_scroll.hpp"

#include <cmath>

namespace grid_wpt {
// Re-layout the same elements after each style change to expose stale sizing.
inline std::string relayout(const Request& r) {
  if (r.property == "lane-scroll") return lane_scroll(r);
  if (r.property.starts_with("lane-viewport-")) return lane_viewport(r);
  if (r.property == "mutations") return relayout_mutations(r);
  if (r.property == "native-text") return relayout_text(r);
  if (r.property == "inline-baseline") return relayout_inline(r);
  if (r.property == "query-resize") return relayout_query(r);
  using namespace cgpui;
  const auto& b = r.boxes.front();
  GridElement root(checked(parse_grid_template(r.css, r.context)), {.base = style_for(b)});
  configure(root, b, {});
  Images images;
  for (std::size_t i = 1; i < r.boxes.size();) root.children().push_back(build_item(r, i, images));
  if (root.children().empty()) throw std::runtime_error("expected a grid child");
  if (r.property.starts_with("grid-template-")) return item_tracks(r, root);
  auto& first = *root.children().front();
  std::istringstream phases(r.to);
  std::ostringstream out;
  std::string change;
  int count = 0;
  while (std::getline(phases, change, '\x1e')) {
    LayoutInput input;
    if (r.property == "item-minimum") {
      configure(first, r.boxes.at(1), checked(parse_grid_placement(change, r.context)));
    } else if (r.property == "translate-x") {
      const auto scroll = relayout_scroll(root, change);
      if (count++) out << ' ';
      out << std::lround(scroll.width) << ' ' << std::lround(scroll.height);
      continue;
    } else if (r.property == "inline-size") {
      root.set_grid_template(checked(parse_grid_template(r.css + ";" + change, r.context)));
    } else if (r.property == "height") {
      const float size = std::stof(change);
      if (!(size > 0) || !std::isfinite(size)) throw std::runtime_error("invalid grid height");
      input.constraints.min_size.height = input.constraints.max_size.height = size;
    } else throw std::runtime_error("unknown relayout operation");
    const auto layout = root.layout(input);
    const auto size = first.layout_bounds().value().size;
    if (count++) out << ' ';
    if (r.property == "item-minimum")
      out << std::setprecision(9) << size.height << "px " << size.width << "px";
    else out << std::lround(r.property == "height" ? size.height : layout.size.height);
  }
  if (count < 2) throw std::runtime_error("relayout requires multiple phases");
  return out.str();
}

} // namespace grid_wpt
