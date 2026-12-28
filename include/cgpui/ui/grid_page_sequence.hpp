#pragma once

#include "cgpui/ui/grid_layout.hpp"

#include <optional>

namespace cgpui {

// Page zero is the host's current (possibly partially filled) page.
// By default recto is right for a left-to-right page progression and
// left for a right-to-left progression, inferred from the outer Grid.
struct GridPageSequence {
  bool first_recto = true;
  std::optional<bool> recto_left;
};

// Supplement break_points(page) with the winning page side on each
// line, including both outside edges. Other lines contain automatic.
[[nodiscard]] std::vector<GridBreak> grid_page_sides(const GridLayout&, bool columns_axis = false);

// As GridLayout::fragments(), with the host's initial spread. A blank
// intervening page has a zero-length clip at the resumption point.
[[nodiscard]] Result<std::vector<GridFragment>> grid_page_fragments(
    const GridLayout&, float page, float first, GridPageSequence sequence, bool columns_axis = false);

} // namespace cgpui
