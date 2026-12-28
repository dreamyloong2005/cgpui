#pragma once

#include "cgpui/ui/element_core.hpp"
#include "cgpui/ui/style.hpp"

namespace flex_wpt {

inline void edge_field(cgpui::Style& style, cgpui::GridPlacement& placement, cgpui::FlexItem& item,
                       std::string_view key, float n) {
  using namespace cgpui;
  const auto sep = key.find_last_of('_');
  const auto side = key.substr(sep + 1);
  if (side != "top" && side != "right" && side != "bottom" && side != "left")
    throw std::runtime_error("unknown flex dimension " + std::string(key));
  const auto member = side == "top" ? &EdgeSizes::top : side == "right" ? &EdgeSizes::right :
      side == "bottom" ? &EdgeSizes::bottom : &EdgeSizes::left;
  const auto flag = side == "top" ? &GridEdgeFlags::top : side == "right" ? &GridEdgeFlags::right :
      side == "bottom" ? &GridEdgeFlags::bottom : &GridEdgeFlags::left;
  const auto group = key.substr(0, sep);
  if (group == "margin") style.margin.*member = n;
  else if (group == "padding") style.padding.*member = n;
  else if (group == "border") style.border_width.*member = n;
  else if (group == "auto_margin") item.auto_margins.*flag = true;
  else if (group == "margin_percent" || group == "padding_percent" ||
           group == "margin_pixels" || group == "padding_pixels") {
    auto& e = group.starts_with("margin") ? placement.margin : placement.padding;
    auto& edge = side == "top" ? e.top : side == "right" ? e.right : side == "bottom" ? e.bottom : e.left;
    if (!edge) edge.emplace();
    (group.ends_with("_percent") ? edge->percent : edge->pixels) = n;
  } else if (group == "relative_percent" || group == "inset_percent") {
    auto& e = placement.inset;
    (side == "top" ? e.top : side == "right" ? e.right : side == "bottom" ? e.bottom : e.left)
        = GridEdgeLength{0, n};
    placement.explicit_insets.*flag = true;
  } else if (group == "inset" || group == "relative" || key == side) {
    style.inset.*member = n;
    placement.explicit_insets.*flag = true;
  } else throw std::runtime_error("unknown edge group");
}

} // namespace flex_wpt
