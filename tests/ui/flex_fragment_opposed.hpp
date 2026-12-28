#pragma once

#include "flex_fragment_paint_axes.hpp"

namespace flex_fragment_checks {

// The child advances from the other physical block edge. The sheet
// still advances in the containing fragmentation context (Break §2).
inline void opposed_columns(FlexWritingMode parent, FlexWritingMode child, bool reversed, bool wrap) {
  using W = FlexWritingMode;
  const bool right = parent == W::vertical_rl || parent == W::sideways_rl;
  auto inner = std::make_unique<FlexElement>(FlexStyle{
      .direction=reversed ? FlexFlow::column_reverse : FlexFlow::column,
      .wrap=FlexWrap::wrap, .row_gap=5, .writing_mode=child});
  inner->set_box_style(Style{}.with_preferred_size({55, 100}));
  for (int i = 0; i < 4; ++i) {
    auto item = swatch({i%2 ? 35.f : 15.f, 50}, i+1);
    if (!i) item->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
    inner->append_child(std::move(item));
  }
  if (wrap) {
    auto middle = std::make_unique<FlexElement>(FlexStyle{.direction=FlexFlow::column, .writing_mode=child});
    auto style = Style{}.with_preferred_size({55, 100});
    style.padding.left = right ? 6 : 2;
    style.padding.right = right ? 2 : 6;
    style.overflow = Overflow::hidden;
    middle->set_box_style(style);
    middle->append_child(std::move(inner));
    inner = std::move(middle);
  }
  FlexElement root(FlexStyle{.direction=FlexFlow::column, .writing_mode=parent});
  auto style = Style{}.with_preferred_size({wrap ? 83.f : 75.f, 100});
  style.overflow = Overflow::hidden;
  root.set_box_style(style);
  root.append_child(swatch({7, 100}, 5));
  root.append_child(std::move(inner));
  root.append_child(swatch({13, 100}, 6));
  (void)root.layout({});
  root.offset_layout({19, 13});
  const int leading = wrap ? 9 : 7, trailing = wrap ? 6 : 0;
  const int first = reversed ? 15 : 35, next = 50-first;
  const auto flow = flex_fragment_flow(root, 90, 90).value();
  if (flow.page_count != 2 || flow.runs.size() != 3 || !flow.runs[1].nested ||
      flow.runs.back().first_page != 1 || flow.runs.back().first_offset != next+trailing)
    throw std::runtime_error("wrong opposite-direction page count or footer: " +
        std::to_string(flow.page_count) + "/" + std::to_string(flow.runs.back().first_offset));
  if (flex_fragment_flow(root, 90, 90, GridFragmentainer::column)->page_count != 1)
    throw std::runtime_error("a page-only break affected a column");
  for (int page = 0; page < 2; ++page) {
    PaintList list;
    paint_flex_fragment(root, list, {{3, 5}, {90, 100}}, 90, page).value();
    for (bool sibling : {false, true}) for (int d = 0; d < 90; ++d) {
      const int local = d-leading;
      int color = 0;
      if (!page && d < 7) color = 5;
      if (!page && local >= 0 && local < first) color = (reversed ? 1 : 2) + (sibling ? 2 : 0);
      if (!page && sibling && local >= first+5 && local < 55) color = reversed ? 4 : 3;
      if (page && !sibling && d < next) color = reversed ? 2 : 1;
      if (page && d >= next+trailing && d < next+trailing+13) color = 6;
      const float y = sibling != (child == W::sideways_lr) ? 80.f : 30.f;
      const auto got = sample(list, {3.5f+(right ? 89-d : d), y});
      if (got != color) throw std::runtime_error("opposed columns page " + std::to_string(page) +
          " at " + std::to_string(d) + ": expected " + std::to_string(color) + " got " + std::to_string(got));
    }
  }
}

inline void opposed_flows() {
  using W = FlexWritingMode;
  for (auto a : {W::vertical_rl, W::sideways_rl}) for (auto b : {W::vertical_lr, W::sideways_lr})
    for (bool reversed : {false, true}) for (bool wrap : {false, true}) {
      opposed_columns(a, b, reversed, wrap);
      opposed_columns(b, a, reversed, wrap);
    }
}

} // namespace flex_fragment_checks
