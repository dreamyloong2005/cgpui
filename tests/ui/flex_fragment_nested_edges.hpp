#pragma once

#include "flex_fragment_inside.hpp"

namespace flex_fragment_checks {

// A trailing margin belongs after the last continuation. The parent's
// padding follows the entire nested flow, not its first visible fragment.
inline void nested_end_space(bool footer, Overflow overflow, bool long_padding, bool automatic = false) {
  FlexElement outer(FlexStyle{.direction=FlexFlow::column, .row_gap=4});
  auto style = Style{}.with_preferred_size({100, automatic ? 68.f : 0.f}); // Plus 2+7 padding.
  style.padding.top = 2;
  style.padding.bottom = long_padding ? 67 : 7;
  style.overflow = overflow;
  style.background_color = Color{7/8.f, 0, 0};
  outer.set_box_style(style);
  auto row = std::make_unique<FlexElement>(FlexStyle{});
  auto row_style = Style{}.with_preferred_size({100, 45});
  row_style.margin.top = 3;
  if (automatic) row->set_flex_item({.auto_margins={.bottom=true}});
  else row_style.margin.bottom = 6;
  row->set_box_style(row_style);
  auto child = split_item();
  child->children()[0]->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
  row->append_child(std::move(child));
  row->append_child(swatch({50, 45}, 3));
  outer.append_child(std::move(row));
  if (footer) outer.append_child(swatch({100, 10}, 4));
  const float height = outer.layout({}).size.height;
  if (height != (footer ? 77 : 63) + (long_padding ? 60 : 0))
    throw std::runtime_error("unexpected unfragmented height: " + std::to_string(height));
  if (footer && outer.children().back()->layout_bounds()->origin.y != 60)
    throw std::runtime_error("wrong unfragmented footer position");
  outer.offset_layout({11, 17});
  const auto flow = flex_fragment_flow(outer, 80, 80).value();
  const int pages = long_padding ? 3 : 2;
  if (flow.page_count != pages || !flow.runs.front().nested)
    throw std::runtime_error("lost nested break with trailing space");
  for (int page = 0; page < pages; ++page) {
    PaintList list;
    paint_flex_fragment(outer, list, {{5, 19}, {100, 80}}, 80, page).value();
    for (int i = -1; i <= 80; ++i) for (bool right : {true, false}) {
      const int end = page == 0 ? 50 : long_padding ? (page == 1 ? 80 : 13) : footer ? 47 : 33;
      int color = i >= 0 && i < end ? 7 : 0;
      if (!page && i >= 5 && i < (right ? 50 : 25)) color = right ? 3 : 1;
      if (page == 1 && !right && i >= 0 && i < 20) color = 2;
      if (page && footer && i >= 30 && i < 40) color = 4;
      const auto pixel = sample(list, {right ? 80.f : 30.f, 19.5f+i});
      if (pixel != color) throw std::runtime_error("nested trailing edge at page " + std::to_string(page)
          + " block " + std::to_string(i) + ": wanted " + std::to_string(color) + " got " + std::to_string(pixel));
    }
  }
}

// Overflow from the first sheet has already been consumed. Counting it
// again as trailing decoration incorrectly extends the second sheet.
inline void nested_overflow() {
  FlexElement root(FlexStyle{.direction=FlexFlow::column});
  root.set_box_style(Style{}.with_preferred_size({100, 45}));
  auto row = std::make_unique<FlexElement>(FlexStyle{.align_items=FlexAlign::flex_start});
  row->set_box_style(Style{}.with_preferred_size({100, 45}));
  auto child = split_item();
  child->children()[0]->set_grid_placement(GridPlacement{.breaks={.after=GridBreak::page}});
  row->append_child(std::move(child));
  row->append_child(swatch({50, 60}, 3));
  root.append_child(std::move(row));
  (void)root.layout({});
  const auto flow = flex_fragment_flow(root, 80, 80).value();
  const auto& parts = flow.runs.front().fragments;
  if (parts.size() != 2 || parts.front().clip.size.height != 60 || parts.back().clip.size.height != 20)
    throw std::runtime_error("visible overflow changed the last continuation: " +
        std::to_string(parts.front().clip.size.height) + "/" + std::to_string(parts.back().clip.size.height));
}

inline void nested_edges() {
  nested_overflow();
  for (auto overflow : {Overflow::visible, Overflow::hidden}) {
    for (bool footer : {true, false}) nested_end_space(footer, overflow, false);
    nested_end_space(false, overflow, true);
    nested_end_space(true, overflow, false, true);
  }
}

} // namespace flex_fragment_checks
