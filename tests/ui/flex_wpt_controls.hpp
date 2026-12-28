#pragma once

#include "cgpui/ui/element_choice_nodes.hpp"
#include "cgpui/ui/element_style_nodes.hpp"

namespace flex_wpt {

// A consistent one-em native indicator in both the reference line and
// the flexbox. This is a sizing test, not a platform theme pixel test.
inline cgpui::AnyElement toggle_control(cgpui::Style style, float em, bool radio, bool standalone) {
  using namespace cgpui;
  if (!(em > 0 && em <= 128)) throw std::runtime_error("invalid toggle size");
  if (standalone) style.margin = {}; // offsetWidth excludes the margins.
  auto indicator = std::make_unique<StyledElement>(Style{.preferred_size={em, em}});
  auto kind = radio ? ToggleControlKind::radio : ToggleControlKind::checkbox;
  return std::make_unique<ToggleControlElement>(kind, "", StyleState{.base=style}, false,
                                                 ClickHandler{}, std::move(indicator));
}

} // namespace flex_wpt
