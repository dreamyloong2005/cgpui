#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/ui/element_grid.hpp"

#include <cmath>

namespace grid_wpt {

// A borderless normal-flow root, flushed once before the height change.
// Do not preserve a tight block constraint when height becomes auto.
inline cgpui::GridLayout layout_height_swap(cgpui::GridElement& root, const Request& r) {
  if (r.boxes.front().values.contains("height") || root.children().empty())
    throw std::runtime_error("unexpected flexible row host");
  std::istringstream heights(r.to);
  std::string value;
  int count = 0, definite = 0;
  cgpui::GridLayout result;
  while (std::getline(heights, value, '\x1e')) {
    cgpui::LayoutInput input;
    if (value != "auto") {
      std::size_t end;
      const float height = std::stof(value, &end);
      if (!(height > 0 && std::isfinite(height)) || end != value.size())
        throw std::runtime_error("invalid definite grid height");
      input.constraints.min_size.height = input.constraints.max_size.height = height;
      ++definite;
    }
    result = root.layout_grid(input);
    ++count;
  }
  if (count != 2 || definite != 1)
    throw std::runtime_error("expected auto and definite heights");
  return result;
}

} // namespace grid_wpt
