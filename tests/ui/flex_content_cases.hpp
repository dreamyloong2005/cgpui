#pragma once

#include "cgpui/ui/element_builder_core.hpp"
#include "cgpui/ui/element_text_nodes.hpp"
#include "cgpui/ui/grid_content.hpp"
#include "cgpui/ui/paint.hpp"
#include "flex_text_margin_cases.hpp"
#include "flex_nested_text_cases.hpp"
#include "flex_text_wrap_cases.hpp"
#include "flex_text_fit_cases.hpp"
#include "flex_pre_cases.hpp"
#include "flex_text_join_cases.hpp"
#include "flex_text_transfer_cases.hpp"

#include <stdexcept>

namespace flex_content_cases {
using namespace cgpui;

inline void whitespace() {
  FlexElement root(FlexStyle{});
  const auto pre = GridWhiteSpace::pre;
  root.append_text("  ", pre);
  if (!root.children().empty()) throw std::runtime_error("pre whitespace created an item");
  root.append_text("abc   ", pre);
  root.append_child(div().size(2, 2).build());
  root.append_text(" def", pre);
  (void)root.remove_child(1);
  const auto& run = dynamic_cast<const LabelElement&>(*root.children().front());
  if (root.children().size() != 1 || run.text() != "  abc    def")
    throw std::runtime_error("pre run lost significant whitespace when rejoined");
  FlexElement clean(FlexStyle{});
  clean.append_text("  ", pre);
  clean.append_child(div().size(2, 2).build());
  clean.append_text("abc", pre);
  if (dynamic_cast<const LabelElement&>(*clean.children()[1]).text() != "abc")
    throw std::runtime_error("whitespace leaked across element boundary");
}

inline void overflowing_absolute() {
  for (bool clip : {false, true}) {
    auto box = div().absolute().max_w(0).max_h(0);
    if (clip) box = std::move(box).overflow_hidden();
    auto root = div().css_flex().size(32, 32)
        .child(std::move(box).child(div().size(40, 40).bg(rgb(255, 0, 0)))).build();
    (void)root->layout({});
    const auto& node = dynamic_cast<FlexElement&>(*root).children()[0];
    PaintList paint;
    root->paint(paint);
    if (node->layout_bounds()->size.width != 0 || paint.commands().size() != 1 ||
        paint.commands()[0].solid_rect.rect.size.width != 40 ||
        paint.commands()[0].clip_rect.has_value() != clip)
      throw std::runtime_error("absolute host must preserve oversized descendants and honor clipping");
  }
}

inline void stacking() {
  for (bool relative : {false, true}) for (bool isolate : {false, true}) {
    auto left = div().size(20, 20).child(div().relative().size(40, 10).z_index(10).bg(rgb(255, 0, 0)))
        .child(div().relative().size(40, 10).z_index(20).bg(rgb(0, 255, 0)));
    if (isolate) left = std::move(left).z_index(0);
    if (relative) left = std::move(left).relative().grid_placement({.order=3});
    auto root = div().css_flex().size(40, 20).child(std::move(left))
        .child(div().size(20, 20).child(div().relative().size(20, 20).z_index(15).bg(rgb(0, 0, 255)))).build();
    auto& flex = dynamic_cast<FlexElement&>(*root);
    dynamic_cast<StyledElement&>(*flex.children()[0]).children()[1]->assign_id({43});
    dynamic_cast<StyledElement&>(*flex.children()[1]).children()[0]->assign_id({44});
    (void)root->layout({});
    PaintList paint;
    root->paint(paint);
    if (paint.commands().size() != 3 || paint.commands().back().solid_rect.color.g != (isolate ? 0 : 1) ||
        root->hit_test({25, 15}).value != (isolate ? 44 : 43))
      throw std::runtime_error("flex descendants must stack and hit in their nearest context");
  }
}

inline void run() {
  text_margins();
  nested_text();
  word_lines();
  text_fit();
  pre_lines();
  text_joins();
  moved_text();
  mixed_space_joins();
  whitespace();
  overflowing_absolute();
  stacking();
}
} // namespace flex_content_cases
