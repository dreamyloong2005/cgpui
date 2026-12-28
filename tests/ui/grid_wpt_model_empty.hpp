#pragma once

#include "grid_wpt_paint.hpp"
#include "grid_wpt_style.hpp"
#include "cgpui/ui/element_grid.hpp"

namespace grid_wpt {

// Empty spans are externally atomic. The paired document reader checks
// the surrounding paragraph tree, text offsets and positioning separately.
inline std::string empty_model_frame(const Request& r) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  const bool in_line = r.underlying == "inline";
  const bool absolute = r.underlying == "absolute";
  if (r.boxes.size() != 1 || absolute != static_cast<bool>(b.get("absolute")) ||
      (!in_line && !absolute && r.underlying != "left" && r.underlying != "right"))
    throw std::runtime_error("invalid empty paragraph frame");
  LayoutInput input;
  input.constraints.max_size = {784, 584};
  PaintList list;
  Size size;
  float baseline = -1;
  if (r.css.empty()) {
    StyledElement block(style_for(b));
    size = block.layout(input).size;
    if (in_line) baseline = size.height; // empty inline-block margin edge
    block.paint(list);
  } else {
    GridElement grid(checked(parse_grid_template(r.css, r.context)), {.base=style_for(b)});
    configure(grid, b, {});
    if ((grid.grid_template().inline_sizing == GridSizing::inline_grid) != in_line)
      throw std::runtime_error("wrong empty Grid display");
    size = grid.layout_grid(input).box.size;
    if (in_line) baseline = grid.block_baseline().value_or(size.height);
    grid.paint(list);
  }
  std::ostringstream out;
  out << std::setprecision(9) << size.width << ' ' << size.height << ' ' << baseline
      << '|' << paint_commands(list, {});
  return out.str();
}

} // namespace grid_wpt
