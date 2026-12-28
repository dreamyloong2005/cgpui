#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_paint.hpp"

namespace grid_wpt {

// Resolve scrollIntoView(block:start) from the first native layout, then
// reflow the sticky descendant with the updated, local scrollport.
inline std::string sticky_scroll(const Request& r, const std::string& source) {
  using namespace cgpui;
  Images images;
  PaintList list;
  const auto& b = r.boxes.front();
  const float w = b.values.at("view_width"), h = b.values.at("view_height");
  if (r.kind != "reftest" || !(w > 0 && h > 0)) throw std::runtime_error("invalid sticky document");
  if (r.property == "sticky-block" && r.boxes.size() == 1 && source.empty()) {
    StyledElement block(style_for(b));
    LayoutInput input;
    input.constraints.min_size.width = input.constraints.max_size.width = w;
    (void)block.layout(input);
    block.paint(list);
    return paint_commands(list, images);
  }
  if (r.property != "sticky-scroll" || r.boxes.size() != 4 || b.get("margin_after") < h ||
      !r.boxes[2].get("paint_label")) throw std::runtime_error("unexpected sticky tree");
  GridElement grid(checked(parse_grid_template(source, r.context)), {.base = style_for(b)});
  for (std::size_t i = 1; i < r.boxes.size();) grid.children().push_back(build_item(r, i, images));
  auto& first = dynamic_cast<GridElement&>(*grid.children().at(0));
  auto& sticky = *first.children().at(0);
  const auto& target = *grid.children().at(1);
  (void)grid.layout_grid({});
  const float top = target.layout_bounds().value().origin.y;
  const auto origin = first.layout_bounds().value().origin;
  auto placement = sticky.grid_placement();
  if (top <= 0 || !placement.sticky) throw std::runtime_error("missing initial sticky viewport");
  placement.sticky->scrollport = {{-origin.x, top - origin.y}, {w, h}};
  sticky.set_grid_placement(std::move(placement));
  const auto final = grid.layout_grid({});
  if (target.layout_bounds().value().origin.y != top || final.box.size.height < top)
    throw std::runtime_error("unstable scroll target");
  grid.offset_layout({0, -top});
  // Preserve every command, including offscreen glyphs; the final native
  // mask comparison clips both trees to the same 800x600 viewport.
  grid.paint(list);
  return paint_commands(list, images);
}

} // namespace grid_wpt
