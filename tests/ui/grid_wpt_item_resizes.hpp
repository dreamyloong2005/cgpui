#pragma once

#include "grid_wpt_inline_line.hpp"
#include "grid_wpt_labels.hpp"
#include "grid_wpt_paint.hpp"
#include "cgpui/ui/element_grid.hpp"

namespace grid_wpt {

inline std::string item_resize(const Request& r) {
  using namespace cgpui;
  const auto& frame = r.boxes.front();
  if (r.kind != "reftest") throw std::runtime_error("expected an item resize diagram");
  if (r.property == "item-block") {
    if (r.boxes.size() != 1 || !r.css.empty() || !(frame.get("width") > 0 && frame.get("height") > 0))
      throw std::runtime_error("invalid static block");
    StyledElement block(style_for(frame));
    (void)block.layout({});
    PaintList list;
    block.paint(list);
    return paint_commands(list, {});
  }
  if (r.boxes.size() != 2 || frame.values.contains("height"))
    throw std::runtime_error("unexpected item resize tree");
  GridElement grid(checked(parse_grid_template(r.css, r.context)), {.base=style_for(frame)});
  Box b = r.boxes[1];
  const bool vertical = b.get("vertical");
  if (vertical != (grid.grid_template().inline_sizing == GridSizing::inline_grid))
    throw std::runtime_error("unexpected resize grid display");
  AnyElement item;
  if (vertical) {
    // The two blank atomic inlines have identical block extents. Legal
    // breaks are between them; an intervening space collapses at a break.
    // WordLayout recomputes the lines under every native area constraint.
    const auto a = b.get("word_0"), z = b.get("word_1");
    const auto strut = measure_text(" ", {}, r.context.em);
    if (!(a > 0 && z > 0 && b.get("line_height") >= strut.logical_size.height))
      throw std::runtime_error("unsupported vertical inline-block size");
    const auto space = b.get("atom_space") ? strut.logical_size.width : 0;
    b.values["min_content"] = std::max(a, z);
    b.values["max_content"] = a + z + space;
    b.values["space_width"] = space;
    item = std::make_unique<AhemBox>(b, style_for(b));
  } else {
    if (!b.get("paint_label") || !frame.get("before"))
      throw std::runtime_error("missing percentage-margin label");
    item = measured_label(r, b);
  }
  configure(*item, b, checked(parse_grid_placement(b.css, r.context)));
  grid.children().push_back(std::move(item));
  LayoutInput input;
  auto& bounds = input.constraints;
  bounds.max_size.width = frame.get("available_width", bounds.max_size.width);
  if (frame.values.contains("after")) {
    if (const auto before = frame.get("before"))
      bounds.min_size.height = bounds.max_size.height = before;
    const auto first = grid.layout_grid(input);
    const auto height = frame.get("after");
    if (!grid.child()->layout_bounds() || !(first.box.size.height > height && height > 0))
      throw std::runtime_error("missing initial height before resize");
    bounds.min_size.height = bounds.max_size.height = height;
  }
  (void)grid.layout_grid(input);
  if (vertical) align_inline_grid(grid);
  return paint(grid);
}

} // namespace grid_wpt
