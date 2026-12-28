#pragma once

#include "flex_fragment_paint_axes.hpp"

namespace flex_fragment_checks {

// A negative trailing margin pulls the following item over the last
// continuation. Its paint still spans the full border box on both sides.
inline void nested_overlap(FlexWritingMode mode, FlexWritingMode child, int margin, int gap, bool force) {
  using W = FlexWritingMode;
  const bool vertical = mode != W::horizontal_tb;
  const bool right = mode == W::vertical_rl;
  const auto size = [vertical](float w, float h) { return vertical ? Size{h, w} : Size{w, h}; };
  FlexElement root(FlexStyle{.direction=FlexFlow::column, .row_gap=static_cast<float>(gap), .writing_mode=mode});
  root.set_box_style(Style{}.with_preferred_size(size(100, 45+margin+gap+14)));
  auto row = std::make_unique<FlexElement>(FlexStyle{.writing_mode=child});
  auto style = Style{}.with_preferred_size(size(100, 45));
  (vertical ? (right ? style.margin.left : style.margin.right) : style.margin.bottom) = static_cast<float>(margin);
  row->set_box_style(style);
  for (int i = 0; i < 2; ++i) {
    auto column = std::make_unique<FlexElement>(FlexStyle{
        .direction=FlexFlow::column, .row_gap=5, .writing_mode=mode});
    column->set_box_style(Style{}.with_preferred_size(size(50, 45)));
    column->append_child(swatch(size(50, 20), 1+i*2));
    column->append_child(swatch(size(50, 20), 2+i*2));
    if (force) column->children()[0]->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
    row->append_child(std::move(column));
  }
  root.append_child(std::move(row));
  root.append_child(swatch(size(50, 14), 5));
  (void)root.layout({});
  const auto footer = *root.children()[1]->layout_bounds();
  const float start = right ? root.layout_bounds()->size.width-footer.origin.x-footer.size.width
                            : vertical ? footer.origin.x : footer.origin.y;
  if (start != 45+margin+gap)
    throw std::runtime_error("bad overlap position before fragmentation: " + std::to_string(start));
  root.offset_layout({13, 11});
  const auto flow = flex_fragment_flow(root, 80, 80).value();
  const int at = (force ? 20 : 45)+margin+gap;
  if (flow.page_count != (force ? 2 : 1) || !flow.runs.front().nested ||
      flow.runs.back().first_offset != at)
    throw std::runtime_error("trailing margin: expected footer at " + std::to_string(at) +
        ", got " + std::to_string(flow.runs.back().first_offset));
  PaintList list;
  paint_flex_fragment(root, list, {{3, 7}, size(100, 80)}, 80, flow.page_count-1).value();
  for (int d = 0; d < 80; ++d) for (int side : {0, 1}) {
    const auto p = size(side ? 75 : 25, (right ? 79-d : d)+.5f);
    const int y = d+(force ? 25 : 0);
    int color = y < 20 ? 1+2*side : y >= 25 && y < 45 ? 2+2*side : 0;
    if (!side && d >= at && d < at+14) color = 5;
    if (sample(list, {3+p.width, 7+p.height}) != color)
      throw std::runtime_error("negative margin clipped overlapping paint at " + std::to_string(d));
  }
}

inline void nested_overlaps() {
  using W = FlexWritingMode;
  for (auto mode : {W::horizontal_tb, W::vertical_rl, W::vertical_lr}) {
    const auto other = mode == W::vertical_rl ? W::vertical_lr : W::vertical_rl;
    for (int gap : {0, 4, 8}) for (int margin : {-6, 0, 6}) for (bool force : {true, false}) {
      nested_overlap(mode, mode, margin, gap, force);
      if (mode != W::horizontal_tb) nested_overlap(mode, other, margin, gap, force);
    }
  }
}

} // namespace flex_fragment_checks
