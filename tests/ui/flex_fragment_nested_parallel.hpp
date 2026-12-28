#pragma once

#include "flex_fragment_paint_axes.hpp"
#include "flex_fragment_opposed.hpp"
#include "flex_fragment_opposed_row.hpp"
#include "flex_fragment_nested_overlap.hpp"
#include "flex_fragment_nested_start.hpp"

namespace flex_fragment_checks {

// The nested first column has a forced break between its items; the
// parallel column finishes on page one. The outer footer follows the join.
inline void nested_columns(FlexWritingMode mode, bool extra_wrapper, Overflow overflow, bool automatic) {
  const bool vertical = mode != FlexWritingMode::horizontal_tb;
  const bool reverse = mode == FlexWritingMode::vertical_rl || mode == FlexWritingMode::sideways_rl;
  const auto size = [&](float w, float h) { return vertical ? Size{h, w} : Size{w, h}; };
  const FlexStyle column{.direction=FlexFlow::column, .writing_mode=mode};
  auto wrapped = std::make_unique<FlexElement>(FlexStyle{
      .direction=FlexFlow::column, .wrap=FlexWrap::wrap, .row_gap=5, .writing_mode=mode});
  wrapped->set_box_style(Style{}.with_preferred_size(size(100, 45)));
  for (int i = 0; i < 4; ++i) {
    auto item = swatch(size(50, 20), i+1);
    if (!i) item->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
    wrapped->append_child(std::move(item));
  }
  if (extra_wrapper) {
    auto middle = std::make_unique<FlexElement>(column);
    middle->set_box_style(Style{}.with_preferred_size(size(100, 45)));
    middle->append_child(std::move(wrapped));
    wrapped = std::move(middle);
  }
  FlexElement root(column);
  auto root_style = Style{}.with_preferred_size(size(100, automatic ? 0.f : 65.f));
  root_style.overflow = overflow;
  root.set_box_style(root_style);
  root.append_child(swatch(size(100, 7), 5));
  root.append_child(std::move(wrapped));
  root.append_child(swatch(size(100, 13), 6));
  const auto measured = root.layout({}).size;
  if ((vertical ? measured.width : measured.height) != 65)
    throw std::runtime_error("unexpected block size before parallel fragmentation");
  root.offset_layout({19, 13});
  auto flow = flex_fragment_flow(root, 65, 65).value();
  if (flow.page_count != 2 || flow.runs.size() != 3 || flow.runs.back().first_page != 1 ||
      flow.runs.back().first_offset != 20)
    throw std::runtime_error("a nested column's local forced break did not advance its outer footer");
  for (int page = 0; page < 2; ++page) {
    PaintList list;
    paint_flex_fragment(root, list, {{3, 5}, size(100, 65)}, 65, page).value();
    for (int block = 0; block < 65; ++block) for (bool second : {false, true}) {
      const int first = block < 7 ? 5 : block < 27 ? (second ? 3 : 1) :
                        second && block >= 32 && block < 52 ? 4 : 0;
      const int tail = block < 20 ? (second ? 0 : 2) : block < 33 ? 6 : 0;
      const auto offset = size((second != (mode == FlexWritingMode::sideways_lr)) ? 75 : 25,
                               (reverse ? 64-block : block)+.5f);
      const auto actual = sample(list, {3+offset.width, 5+offset.height});
      if (actual != (page ? tail : first))
        throw std::runtime_error("nested parallel column on page " + std::to_string(page) +
            " at block " + std::to_string(block) + ": expected " + std::to_string(page ? tail : first) +
            ", observed " + std::to_string(actual));
    }
  }
  if (flex_fragment_flow(root, 65, 65, GridFragmentainer::column)->page_count != 1)
    throw std::runtime_error("page force split a column fragmentainer");
}

inline void nested_parallel() {
  opposed_flows();
  opposed_rows();
  nested_overlaps();
  nested_starts();
  using W = FlexWritingMode;
  for (auto mode : {W::horizontal_tb, W::vertical_lr, W::vertical_rl, W::sideways_lr, W::sideways_rl})
    for (bool wrap : {false, true})
      for (auto overflow : {Overflow::visible, Overflow::hidden})
        for (bool automatic : {false, true}) nested_columns(mode, wrap, overflow, automatic);
}

} // namespace flex_fragment_checks
