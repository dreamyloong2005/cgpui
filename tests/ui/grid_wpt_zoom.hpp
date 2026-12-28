#pragma once

#include "grid_wpt_boxes.hpp"
#include "cgpui/ui/grid_zoom.hpp"

#include <cmath>

namespace grid_wpt {

// Restricted to the fixed, unpositioned blocks extracted by harness_boxes.
// Perform a scaled layout and read the used list back in local CSS pixels.
inline std::string zoomed_tracks(Request r) {
  using namespace cgpui;
  auto& b = r.boxes.front();
  const auto zoom = b.get("uniform_zoom");
  auto grid = checked(zoom_grid_template(checked(parse_grid_template(r.css, r.context)), zoom));
  for (auto& box : r.boxes) {
    if (!box.css.empty() || !box.tracks.empty())
      throw std::runtime_error("unsupported zoomed descendant");
    for (auto& [name, value] : box.values) {
      if (name == "hidden" || name == "uniform_zoom") continue;
      if (!(name.ends_with("width") || name.ends_with("height") || name.ends_with("_content") ||
            name.starts_with("margin_") || name.starts_with("padding_")))
        throw std::runtime_error("unsupported zoomed box input");
      value *= zoom;
      if (!std::isfinite(value)) throw std::runtime_error("zoom overflow");
    }
  }
  GridElement root(std::move(grid), {.base = style_for(b)});
  configure(root, b, {});
  Images images;
  for (std::size_t i = 1; i < r.boxes.size();) root.children().push_back(build_item(r, i, images));
  const auto layout = root.layout_grid({});
  if (r.property == "grid-template-rows") return checked(unzoom_grid_tracks(layout.rows, zoom));
  if (r.property == "grid-template-columns") return checked(unzoom_grid_tracks(layout.columns, zoom));
  throw std::runtime_error("expected a zoomed track list");
}

} // namespace grid_wpt
