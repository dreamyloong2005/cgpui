#pragma once

#include "cgpui/ui/grid_page_sequence.hpp"

namespace cgpui::grid_detail {

struct GridClipWindow {
  float leading = 0; // Source before page zero, not more available page space.
  std::optional<std::size_t> pages;
};

// One clip per consumed fragment, before inserting blank spread pages.
[[nodiscard]] Result<std::vector<GridFragment>> grid_clips(
    const GridLayout&, float page, float first, GridFragmentainer host, bool columns, bool lines = false,
    GridClipWindow window = {});
[[nodiscard]] GridPageSequence resolve_sequence(GridPageSequence, const GridLayout&);

struct PageSides {
  GridPageSequence sequence;
  std::vector<GridBreak> sides;

  PageSides(GridPageSequence, const GridLayout&, bool columns, GridFragmentainer);
  [[nodiscard]] std::size_t destination(std::size_t line, std::size_t next) const;
};

} // namespace cgpui::grid_detail
