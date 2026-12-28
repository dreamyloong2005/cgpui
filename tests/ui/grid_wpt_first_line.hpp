#pragma once

#include "grid_wpt_bounds.hpp"
#include "grid_wpt_style.hpp"
#include "cgpui/ui/grid_text.hpp"

namespace grid_wpt {

inline cgpui::GridTextScope line_scope(const Box& b, bool grid, bool following = false) {
  cgpui::GridTextScope result{grid, following};
  if (b.values.contains("first_line")) result.first_line = b.get("first_line");
  if (b.values.contains("first_letter")) result.first_letter = b.get("first_letter");
  return result;
}

inline cgpui::AnyElement first_line_label(Box b, std::span<const cgpui::GridTextScope> scopes) {
  using namespace cgpui;
  const auto text = grid_anonymous_text(PaintLabel(b).text);
  if (text.empty()) throw std::runtime_error("missing first line");
  measure_paint_label(b);
  b.values["line_height"] = checked(grid_text_first_height(b.get("line_height"), scopes));
  return std::make_unique<AhemBox>(b, style_for(b));
}

inline std::string first_line_bounds(const Request& r) {
  using namespace cgpui;
  if (r.kind != "geometry" || r.boxes.size() < 3)
    throw std::runtime_error("expected a grid with text items");
  const auto& b = r.boxes[0];
  const auto& g = r.boxes[1];
  const auto n = static_cast<std::size_t>(g.get("child_count"));
  if (!n || n > 128 || r.boxes.size() < n + 2 || r.boxes.size() > n + 3)
    throw std::runtime_error("bad text item count");
  StyledElement wrapper(style_for(b));
  auto grid = std::make_unique<GridElement>(checked(parse_grid_template(g.tracks, r.context)),
                                            StyleState{.base = style_for(g)});
  for (std::size_t i = 2; i < 2 + n; ++i) {
    const auto& child = r.boxes[i];
    const GridTextScope path[]{line_scope(b, false), line_scope(g, true), line_scope(child, false)};
    const std::size_t depth = child.get("anonymous") ? 2 : 3;
    grid->children().push_back(first_line_label(child, std::span(path, depth)));
  }
  wrapper.children().push_back(std::move(grid));
  if (r.boxes.size() == n + 3) {
    const auto& after = r.boxes.back();
    const GridTextScope path[]{line_scope(b, false), line_scope(after, false, true)};
    wrapper.children().push_back(first_line_label(after, path));
  }
  LayoutInput input;
  input.constraints.max_size.width = b.get("width");
  (void)wrapper.layout(input);
  return measured_bounds(wrapper);
}

} // namespace grid_wpt
