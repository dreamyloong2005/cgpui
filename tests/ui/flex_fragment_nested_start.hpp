#pragma once

#include "flex_fragment_paint_axes.hpp"

namespace flex_fragment_checks {

// A negative block-start margin puts the first fragment of the row
// over its predecessor. Its two children still fragment independently.
inline void nested_start(FlexWritingMode mode, bool flip, int margin, int gap, bool force, bool defer,
                         int extent = 80, bool tail = true) {
  const bool vertical = mode != FlexWritingMode::horizontal_tb;
  const bool right = mode == FlexWritingMode::vertical_rl;
  const auto size = [vertical](float w, float h) { return vertical ? Size{h, w} : Size{w, h}; };
  const int start = 14 + gap + margin, height = start + 45 + (tail ? gap+7 : 0);
  FlexElement root(FlexStyle{.direction=flip ? FlexFlow::column_reverse : FlexFlow::column,
                             .row_gap=static_cast<float>(gap), .writing_mode=mode});
  root.set_box_style(Style{}.with_preferred_size(size(100, height)));
  auto row = std::make_unique<FlexElement>(FlexStyle{.writing_mode=mode});
  auto style = Style{}.with_preferred_size(size(100, 45));
  (vertical ? (right ? style.margin.right : style.margin.left) : style.margin.top) = static_cast<float>(margin);
  row->set_box_style(style);
  auto column = std::make_unique<FlexElement>(FlexStyle{
      .direction=FlexFlow::column, .row_gap=5, .writing_mode=mode});
  column->set_box_style(Style{}.with_preferred_size(size(50, 45)));
  column->append_child(swatch(size(50, 20), 1));
  column->append_child(swatch(size(50, 20), 2));
  if (force) column->children()[0]->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
  row->append_child(std::move(column));
  row->append_child(swatch(size(50, 45), 3));
  auto header = swatch(size(50, 14), 4);
  auto footer = swatch(size(100, 7), 5);
  if (flip && tail) root.append_child(std::move(footer));
  if (!flip) root.append_child(std::move(header));
  root.append_child(std::move(row));
  if (flip) root.append_child(std::move(header));
  if (!flip && tail) root.append_child(std::move(footer));
  (void)root.layout({});
  if (right) root.offset_layout({static_cast<float>(extent-height), 0});
  const int first = defer ? 14 : extent;
  const auto flow = flex_fragment_flow(root, extent, first).value();
  const int at = defer ? 0 : start;
  const int after = (force ? 20 : at+45) + gap;
  if (flow.page_count != 1u + defer + force || flow.runs.size() != 2u + tail || !flow.runs[1].nested ||
      flow.runs[1].first_offset + flow.runs[1].nested_inset != at ||
      (tail && flow.runs[2].first_offset != after))
    throw std::runtime_error("wrong nested start or footer: " + std::to_string(at) + "/" + std::to_string(after));
  PaintList continuous;
  root.paint(continuous);
  for (std::size_t page = 0; page < flow.page_count; ++page) {
    PaintList list;
    paint_flex_fragment(root, list, {{}, size(100, extent)}, first, page).value();
    for (bool side : {true, false}) for (int d = 0; d < extent; ++d) {
      const auto pos = size(side ? 75 : 25, (right ? extent-1-d : d)+.5f);
      const Point p{pos.width, pos.height};
      int color;
      if (defer && !page) color = !side && d >= extent-first ? 4 : 0;
      else if (force && page+1 == flow.page_count)
        color = !side && d < 20 ? 2 : tail && d >= after && d < after+7 ? 5 : 0;
      else if (defer) color = side ? (d < 45 ? 3 : 0) : (d < 20 ? 1 : 0);
      else {
        color = sample(continuous, p);
        if (force && (color == 2 || color == 5)) color = 0;
      }
      if (sample(list, p) != color)
        throw std::runtime_error("wrong nested start paint at block " + std::to_string(d));
    }
  }
}

inline void nested_starts() {
  using W = FlexWritingMode;
  for (auto mode : {W::horizontal_tb, W::vertical_rl, W::vertical_lr}) for (bool flip : {false, true}) {
    for (int gap : {0, 4}) for (int margin : {-6, 0, 6}) for (bool force : {false, true})
      nested_start(mode, flip, margin, gap, force, false);
    nested_start(mode, flip, -6, 0, true, true);
    for (int extent : {53, 80}) nested_start(mode, flip, -6, 0, false, false, extent, false);
  }
}

} // namespace flex_fragment_checks
