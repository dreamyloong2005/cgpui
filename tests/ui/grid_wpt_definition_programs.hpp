#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_paint.hpp"
#include "grid_wpt_relayout_size.hpp"

namespace grid_wpt {

// Replay on retained native objects. Neither track strings nor dimensions
// from the separate match document are available to these programs.
inline std::string definition_program(const Request& r) {
  using namespace cgpui;
  if (r.kind != "reftest") throw std::runtime_error("expected a track reftest");
  const auto& b = r.boxes.front();
  GridElement root(checked(parse_grid_template(r.css, r.context)), {.base=style_for(b)});
  configure(root, b, checked(parse_grid_placement(b.css, r.context)));
  Images images;
  for (std::size_t i = 1; i < r.boxes.size();) root.children().push_back(build_item(r, i, images));
  LayoutInput input;
  input.constraints.max_size.width = b.get("available_width", 784);
  if (r.property == "definition-log") {
    const auto result = root.layout_grid(input);
    const auto log = "grid: " + result.rows.resolved_css() + " / " + result.columns.resolved_css() + ";";
    return log + " | " + paint(root, images);
  }
  if (r.property == "definition-aspect") {
    if (r.to != "height" || !root.grid_placement().aspect_ratio)
      throw std::runtime_error("expected height-driven repeat resize");
    resize_repeat(root, r, input);
  } else if (r.property == "definition-lines") {
    if (root.children().size() != 1 || r.to.empty() || r.to == r.css)
      throw std::runtime_error("missing named line mutation");
    (void)root.layout_grid(input);
    root.set_grid_template(checked(parse_grid_template(r.to, r.context)));
  } else if (r.property == "definition-width") {
    if (root.children().size() != 1 || r.to != "width:min-content" || r.underlying.empty())
      throw std::runtime_error("missing conditional repeat mutation");
    (void)root.layout_grid(input);
    auto& nested = dynamic_cast<GridElement&>(*root.child());
    // Ordinary nested grids don't export subgrid snapshots. Read the
    // tracks with their actual marginless allocation, not the max-width.
    const auto allocated = nested.layout_bounds().value().size;
    const auto used = nested.layout_grid({.constraints={allocated, allocated}});
    if (used.columns.resolved_css() == r.underlying) {
      auto next = nested.grid_template();
      next.inline_sizing = GridSizing::min_content;
      nested.set_grid_template(std::move(next));
      configure(nested, r.boxes[1], checked(parse_grid_placement(r.to, r.context)));
    }
  } else {
    throw std::runtime_error("unknown track mutation");
  }
  (void)root.layout_grid(input);
  return paint(root, images);
}

} // namespace grid_wpt
