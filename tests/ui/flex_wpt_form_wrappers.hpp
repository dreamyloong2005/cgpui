#pragma once

#include "flex_wpt_button_percent.hpp"
#include "flex_wpt_fields.hpp"

namespace flex_wpt {

inline cgpui::AnyElement flex_control(const Box& b, std::unique_ptr<cgpui::FlexElement> row) {
  using namespace cgpui;
  if (b.form.button && b.item.inline_block) return inline_button(b.style, std::move(row));
  if (b.form.button)
    return std::make_unique<ButtonElement>("", StyleState{}, ClickHandler{}, std::move(row));
  if (!b.form.fieldset) return row;
  // HTML fieldset: the outside owns its min-height and border, the
  // anonymous flex formatting context gets the available inline size.
  Style content;
  content.preferred_size.width = b.style.preferred_size.width;
  row->set_box_style(content);
  auto outer = b.style;
  outer.border_width = {};
  outer.padding = b.style.border_width;
  outer.margin = {};
  return std::make_unique<StyledElement>(std::move(outer), std::move(row));
}

} // namespace flex_wpt
