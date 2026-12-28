#pragma once

#include "cgpui/renderer/text/text_measurement.hpp"
#include "cgpui/ui/element_scroll_nodes.hpp"
#include "cgpui/ui/grid_lane_containment.hpp"
#include "grid_wpt_protocol.hpp"

#include <cmath>
#include <iomanip>

namespace grid_wpt {

// WHATWG HTML §Rendering: an empty multiple select is a list box with
// four rows by default. CGPUI's ScrollableListElement has no reserved
// scrollbar gutter. With no labels its unstyled client width is the
// natural empty viewport width. Border and margin are outside client*.
inline std::string lane_list_bounds(const Request& r, const std::string& css) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  const float rows = b.get("list_rows", 4);
  if (r.kind != "geometry" || r.boxes.size() != 1 || !(rows >= 2 && rows <= 1000) ||
      rows != std::floor(rows) || !(r.context.em > 0))
    throw std::runtime_error("expected a text-free multiple select");
  Style style;
  style.font.family = b.css;
  style.font_size = r.context.em;
  const auto metrics = measure_text(" ", style.font, style.font_size).line_metrics;
  if (!(metrics.line_height > 0 && std::isfinite(metrics.line_height)))
    throw std::runtime_error("missing list row metrics");
  style.preferred_size.height = metrics.line_height * rows;
  ScrollState state;
  ScrollableListElement list(state, style, {});
  const auto empty = list.layout({}).size;
  if (r.property == "list-reference") {
    if (!css.empty() || b.values.contains("inner_width") || b.values.contains("inner_height"))
      throw std::runtime_error("a reference must not have size containment");
  } else {
    if (r.property != "list-viewport" || r.context.profile != GridCssProfile::lanes)
      throw std::runtime_error("unexpected list measurement");
    const auto grid = checked(parse_grid_template(css, r.context));
    if (!grid.lanes || grid.lanes->display != GridLaneDisplay::block)
      throw std::runtime_error("expected a grid-lanes list");
    GridLaneContainment containment{.empty_control=empty};
    if (b.values.contains("inner_width")) containment.width = b.get("inner_width");
    if (b.values.contains("inner_height")) containment.height = b.get("inner_height");
    const auto outer = checked(layout_size_contained_grid_lanes(grid, {}, {.intrinsic=true}, containment));
    const Size size{outer.grid_size, outer.stacking_extent};
    (void)list.layout({.constraints = {size, size}});
  }
  const auto viewport = state.viewport_size();
  std::ostringstream out;
  out << std::setprecision(9) << "0 0 " << viewport.width << ' ' << viewport.height
      << ":0 0 0 0 0 0 0 0";
  return out.str();
}

} // namespace grid_wpt
