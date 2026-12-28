#pragma once

#include "cgpui/prelude.hpp"

#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

namespace grid_test {

inline const cgpui::GridElement& grid_node(const cgpui::AnyElement& item) {
  return dynamic_cast<const cgpui::GridElement&>(*item);
}

inline void expect(const cgpui::AnyElement& root, std::size_t index,
                   cgpui::Rect expected, float tolerance = 0.002F) {
  const auto bounds = grid_node(root).children().at(index)->layout_bounds();
  if (!bounds) throw std::runtime_error("item has no layout");
  auto check = [index, tolerance](float got, float wanted, const char* axis) {
    if (!(std::abs(got - wanted) <= tolerance)) {
      throw std::runtime_error("item " + std::to_string(index) + " " + axis +
          ": expected " + std::to_string(wanted) + ", got " + std::to_string(got));
    }
  };
  check(bounds->origin.x, expected.origin.x, "x");
  check(bounds->origin.y, expected.origin.y, "y");
  check(bounds->size.width, expected.size.width, "width");
  check(bounds->size.height, expected.size.height, "height");
}

} // namespace grid_test
