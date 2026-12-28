#pragma once

#include "grid_wpt_paint.hpp"
#include "grid_wpt_style.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/grid_content.hpp"

namespace grid_wpt {

// A display:none child emits no box. Once shown it splits the text
// sequence, but as an absolute box must never take a row of its own.
inline std::string separate_text(const Request& r, cgpui::GridElement& grid,
                                 const cgpui::GridTextFactory& label) {
  using namespace cgpui;
  const auto split = r.boxes.front().get("split");
  if (r.boxes.size() != 4 || !r.boxes[2].get("absolute") ||
      !(split > 0 && split < r.to.size() && split == std::floor(split)))
    throw std::runtime_error("missing absolute text separator");
  const auto separator = [&] {
    auto span = std::make_unique<StyledElement>(style_for(r.boxes[2]));
    configure(*span, r.boxes[2], {});
    return span;
  };
  auto& items = grid.children();
  if (r.underlying == "reveal-span") {
    const auto index = static_cast<std::size_t>(split);
    const auto a = r.to.substr(0, index), b = r.to.substr(index);
    for (const bool visible : {false, true}) {
      std::vector<GridContent> nodes;
      nodes.emplace_back(a);
      if (visible) nodes.emplace_back(separator());
      nodes.emplace_back(b);
      items = checked(make_grid_items(std::move(nodes), label));
      if (!visible && (grid.layout_grid({}).rows.sizes.size() != 1 || items.size() != 1))
        throw std::runtime_error("unexpected initial anonymous items");
    }
  } else {
    // Build the independent, static control from the two visible runs.
    items.push_back(label(PaintLabel(r.boxes[1]).text));
    items.push_back(separator());
    items.push_back(label(PaintLabel(r.boxes[3]).text));
  }
  if (grid.layout_grid({}).rows.sizes.size() != 2 || items.size() != 3 ||
      items[1]->position() != Position::absolute || !items[1]->layout_bounds())
    throw std::runtime_error("absolute separator changed Grid flow");
  return paint(grid);
}

} // namespace grid_wpt
