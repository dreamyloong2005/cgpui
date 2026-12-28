#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_paint.hpp"
#include "cgpui/ui/grid_subgrid_scroll.hpp"

namespace grid_wpt {

inline std::string scroll_item_panel(const Request& r) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() != 3)
    throw std::runtime_error("expected one scrolling item with a percentage child");
  const auto& b = r.boxes[1];
  auto placement = checked(parse_grid_placement(b.css, r.context));
  if (!b.get("scrollable_x") || !b.get("scrollable_y") || !placement.writing_mode)
    throw std::runtime_error("missing scroll axes or writing mode");
  // A stretched block with no own fixed size reserves both mandatory
  // gutters as noncontent edges, just as a stretched subgrid does.
  GridTemplate flow;
  flow.writing_mode = *placement.writing_mode;
  const Size bars{b.values.at("bar_width"), b.values.at("bar_height")};
  const auto port = checked(reserve_subgrid_scrollbars(flow, style_for(b),
      {GridOverflow::scroll, GridOverflow::scroll, bars}, false));
  Images images;
  std::size_t i = 2;
  auto item = std::make_unique<StyledElement>(port.style, build_item(r, i, images));
  configure(*item, b, std::move(placement));
  GridElement root(checked(parse_grid_template(r.css, r.context)), {.base=style_for(r.boxes.front())});
  root.children().push_back(std::move(item));
  const auto layout = root.layout_grid({.constraints={.max_size={784, 584}}});
  const auto& block = dynamic_cast<const StyledElement&>(*root.child());
  const auto& s = block.style();
  const auto& m = s.margin;
  const auto& border = s.border_width;
  const auto& g = port.reserved;
  const auto [p, size] = block.layout_bounds().value();
  const float x = p.x + m.left + border.left + g.left, y = p.y + m.top + border.top + g.top;
  const float w = size.width - m.left - m.right - border.left - border.right - g.left - g.right;
  const float h = size.height - m.top - m.bottom - border.top - border.bottom - g.top - g.bottom;
  const auto [origin, leaf] = block.child()->layout_bounds().value();
  if (origin.x < x || origin.y < y || origin.x + leaf.width > x+w || origin.y + leaf.height > y+h)
    throw std::runtime_error("percentage child protrudes into scrollbar space");
  // Identical physical client and content rectangles, two forced bars and
  // no overflow determine the host scrollbar appearance on both sides.
  std::ostringstream out;
  out << std::setprecision(9) << x << ' ' << y << ' ' << w << ' ' << h << ' '
      << port.horizontal << ' ' << port.vertical << ' ' << origin.x << ' ' << origin.y << ' '
      << leaf.width << ' ' << leaf.height << " | " << layout.box.size.width << ' ' << layout.box.size.height
      << " 0 : " << paint(root, images);
  return out.str();
}

} // namespace grid_wpt
