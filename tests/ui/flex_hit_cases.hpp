#pragma once

#include "cgpui/ui/element_builder_core.hpp"
#include "cgpui/ui/paint.hpp"

#include <stdexcept>

namespace flex_hit_cases {

inline void overflow() {
  using namespace cgpui;
  FlexElement row(FlexDirection::row);
  row.assign_id({41});
  auto style = Style{}.with_preferred_size({30, 10});
  row.set_box_style(style);
  row.append_child(div().size(50, 10).flex_shrink(0).bg(rgb(0, 128, 0)).build());
  row.children()[0]->assign_id({42});
  (void)row.layout({});
  if (row.hit_test({40, 5}).value || row.hit_test({20, 5}).value != 42)
    throw std::runtime_error("legacy row hits stay inside the container");

  row.set_css_style({});
  (void)row.layout({});
  PaintList visible;
  row.paint(visible);
  if (visible.commands().size() != 1 || visible.commands()[0].clip_rect ||
      !contains(visible.commands()[0].solid_rect.rect, {40, 5}) ||
      row.hit_test({40, 5}).value != 42 || row.hit_test({55, 5}).value)
    throw std::runtime_error("visible Flex overflow must hit the child but not extend the parent");

  style.overflow = Overflow::hidden;
  row.set_box_style(style);
  (void)row.layout({});
  if (row.hit_test({40, 5}).value || row.hit_test({20, 5}).value != 42)
    throw std::runtime_error("hidden overflow must clip child hits to the Flex bounds");

  row.set_box_style(style.with_clip_rect({.size={10, 10}}));
  (void)row.layout({});
  if (row.hit_test({5, 5}).value != 42 || row.hit_test({20, 5}).value != 41)
    throw std::runtime_error("explicit Flex clip masks descendants, not the container itself");
}

} // namespace flex_hit_cases
