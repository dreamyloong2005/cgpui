#pragma once
#include "grid_wpt_ahem.hpp"
#include "grid_wpt_scroll_frame.hpp"

namespace grid_wpt {

inline cgpui::Style style_for(const Box& b) {
  cgpui::Style s;
  s.preferred_size = {b.get("width"), b.get("height")};
  s.min_size = {b.get("min_width"), b.get("min_height")};
  s.max_size = {b.get("max_width", s.max_size.width), b.get("max_height", s.max_size.height)};
  if (b.values.contains("width_percent")) s.percentage_size.width = b.get("width_percent");
  if (b.values.contains("height_percent")) s.percentage_size.height = b.get("height_percent");
  const auto edges = [&](const std::string& prefix) {
    return cgpui::EdgeSizes{b.get(prefix + "top"), b.get(prefix + "right"),
                            b.get(prefix + "bottom"), b.get(prefix + "left")};
  };
  s.padding = edges("padding_");
  s.margin = edges("margin_");
  s.border_width = edges("border_");
  if (b.values.contains("fill_r")) s.background_color = box_color(b, "fill_");
  if (b.values.contains("stroke_r")) s.border_color = box_color(b, "stroke_");
  s.z_index = static_cast<int>(b.get("z"));
  s.inset = edges("");
  if (b.get("absolute")) s.position = cgpui::Position::absolute;
  if (b.get("fixed")) s.position = cgpui::Position::fixed;
  if (b.get("hidden")) s.overflow = cgpui::Overflow::hidden;
  if (b.values.contains("gutter_width")) apply_scroll_frame(b, s);
  return s;
}

inline void configure(cgpui::Element& e, const Box& b, cgpui::GridPlacement p) {
  const auto style = style_for(b);
  e.set_position(style.position);
  e.set_z_index(style.z_index);
  e.set_inset(style.inset);
  p.stack_level_zero = b.get("stack_level_zero") != 0;
  p.relative_container = b.get("item_position_host") && !b.get("static_wrapper");
  if (b.values.contains("sticky_width") || b.values.contains("sticky_height")) {
    const cgpui::Rect viewport{{b.get("sticky_x"), b.get("sticky_y")},
                               {b.get("sticky_width"), b.get("sticky_height")}};
    if (b.get("absolute") || (viewport.size.width <= 0 && viewport.size.height <= 0))
      throw std::runtime_error("invalid sticky scrollport");
    p.sticky = cgpui::GridStickyPosition{viewport};
  }
  if (b.get("viewport_cb")) p.external_containing_block = cgpui::Rect{{-8, -8}, {800, 600}};
  if (b.values.contains("cb_width") || b.values.contains("cb_height") ||
      b.values.contains("cb_x") || b.values.contains("cb_y")) {
    if (p.external_containing_block || b.get("cb_width") <= 0 || b.get("cb_height") <= 0 ||
        !b.values.contains("cb_x") || !b.values.contains("cb_y") || !b.get("absolute"))
      throw std::runtime_error("invalid external containing block");
    p.external_containing_block = cgpui::Rect{{b.get("cb_x"), b.get("cb_y")},
                                             {b.get("cb_width"), b.get("cb_height")}};
  }
  if (b.values.contains("scrollable_x")) p.scrollable_x = b.get("scrollable_x") != 0;
  if (b.values.contains("scrollable_y")) p.scrollable_y = b.get("scrollable_y") != 0;
  const auto zero = [&](const char* key) { return b.get(key, -1) == 0; };
  p.zeros = {zero("width"), zero("height"), zero("min_width"), zero("min_height")};
  p.explicit_insets = {b.values.contains("left"), b.values.contains("right"),
                       b.values.contains("top"), b.values.contains("bottom")};
  e.set_grid_placement(std::move(p));
}

} // namespace grid_wpt
