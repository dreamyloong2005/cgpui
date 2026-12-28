#pragma once

#include "flex_fragment_paint_axes.hpp"

namespace flex_fragment_checks {

// One item exposes its own column's cut to the row. Its sibling
// finishes on the first full sheet and must not be replayed.
inline void opposed_row(bool right, bool flip, bool aligned, float available) {
  using W = FlexWritingMode;
  const auto parent = right ? W::vertical_rl : W::vertical_lr;
  const auto mode = right ? W::vertical_lr : W::vertical_rl;
  FlexElement root(FlexStyle{.direction=FlexFlow::column, .writing_mode=parent});
  root.set_box_style(Style{}.with_preferred_size({72, 100}));
  auto row = std::make_unique<FlexElement>(FlexStyle{.writing_mode=mode});
  row->set_box_style(Style{}.with_preferred_size({55, 100}));
  auto part = std::make_unique<FlexElement>(FlexStyle{
      .direction=flip ? FlexFlow::column_reverse : FlexFlow::column,
      .row_gap=5, .writing_mode=aligned ? parent : mode});
  part->set_box_style(Style{}.with_preferred_size({55, 50}));
  part->append_child(swatch({15, 50}, 1));
  part->append_child(swatch({35, 50}, 2));
  part->children()[1]->set_grid_placement(GridPlacement{.breaks={.before=GridBreak::page}});
  const auto& node = *part->children()[0];
  row->append_child(std::move(part));
  row->append_child(swatch({55, 50}, 3));
  root.append_child(std::move(row));
  root.append_child(swatch({17, 100}, 4));
  (void)root.layout({});
  root.offset_layout({20, 14});
  const auto origin = node.layout_bounds()->origin.x;
  const bool second = aligned == flip;
  const int first = second ? 35 : 15;
  const auto start = available < 55 ? 1u : 0u;
  const auto flow = flex_fragment_flow(root, 80, available).value();
  if (flow.runs.size() != 2 || flow.page_count != start+2 || !flow.runs[0].nested ||
      flow.runs[1].first_page != start+1 || flow.runs[1].first_offset != 50-first)
    throw std::runtime_error("wrong opposed row advancement");
  const auto& parts = flow.runs[0].nested->runs.front().fragments;
  if (parts.size() != 2 || parts.front().clip.size.width != first ||
      parts.back().block_offset != first+5 || !parts.front().forced_after)
    throw std::runtime_error("opposite direction lost a nested gutter or force");
  for (std::size_t page = 0; page < flow.page_count; ++page) {
    PaintList list;
    paint_flex_fragment(root, list, {{5, 12}, {80, 100}}, available, page).value();
    for (int i = 0; i < 80; ++i) {
      const auto d = i - (page ? 0 : 80-available);
      const auto x = 5.5f + (right ? 79-i : i);
      const bool here = page == start && d >= 0;
      const bool last = page == start+1;
      const int tail = last && d >= 50-first && d < 67-first ? 4 : 0;
      const int split = here && d < first ? (second ? 2 : 1) :
                        last && d < 50-first ? (second ? 1 : 2) : tail;
      if (sample(list, {x, 37}) != split || sample(list, {x, 87}) != (here && d < 55 ? 3 : tail))
        throw std::runtime_error("opposed row painted a repeated sibling or a shifted continuation");
    }
  }
  if (node.layout_bounds()->origin.x != origin || flex_fragment_flow(root, 80, available)->page_count != start+2)
    throw std::runtime_error("opposed projection changed retained layout");
}

inline void opposed_rows() {
  for (bool right : {false, true}) for (bool flip : {false, true}) for (bool aligned : {false, true})
    for (float first : {0.f, 54.f, 55.f, 80.f}) opposed_row(right, flip, aligned, first);
}

} // namespace flex_fragment_checks
