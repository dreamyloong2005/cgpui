#pragma once

#include "flex_wpt_css.hpp"
#include "cgpui/ui/element_grid.hpp"

namespace flex_wpt {

inline cgpui::GridWritingMode placement_mode(cgpui::FlexWritingMode wm) {
  using G = cgpui::GridWritingMode;
  using W = cgpui::FlexWritingMode;
  if (wm == W::vertical_lr) return G::vertical_lr;
  if (wm == W::vertical_rl) return G::vertical_rl;
  if (wm == W::sideways_lr) return G::sideways_lr;
  if (wm == W::sideways_rl) return G::sideways_rl;
  return G::horizontal_tb;
}

// The bridge passes only parsed declaration strings. Keep placement
// dimensions and insets set by the shared box reader.
struct GridInputs {
  bool container = false;
  bool item = false;
  std::optional<cgpui::GridTemplate> tracks;

  void parse(const std::string& css, cgpui::GridPlacement& placement) {
    if (container && item) throw std::runtime_error("nested grid items are not supported");
    std::istringstream declarations(css);
    std::string part, filtered;
    while (std::getline(declarations, part, ';')) {
      const auto key = part.substr(0, part.find(':'));
      if (container && (key.starts_with("flex-") || key == "align-self" || key == "order" || key == "box-sizing"))
        continue;
      if (item && key != "align-self" && key != "justify-self" && key != "order" && key != "direction" &&
          key != "writing-mode" && key != "text-orientation") continue;
      filtered += part + ";";
    }
    if (container) tracks = css_detail::checked(cgpui::parse_grid_template(filtered));
    if (item) {
      auto parsed = css_detail::checked(cgpui::parse_grid_placement(filtered));
      placement.order = parsed.order;
      placement.align_self = parsed.align_self;
      placement.justify_self = parsed.justify_self;
      placement.unsafe_align_self = parsed.unsafe_align_self;
      placement.unsafe_justify_self = parsed.unsafe_justify_self;
    }
  }
};

} // namespace flex_wpt
