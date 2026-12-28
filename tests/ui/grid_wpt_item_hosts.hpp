#pragma once
#include "grid_wpt_item_flex.hpp"
#include "grid_wpt_item_states.hpp"
#include "grid_wpt_item_text.hpp"
#include "grid_wpt_item_resizes.hpp"
#include "grid_wpt_item_frames.hpp"
#include "grid_wpt_item_scroll.hpp"
#include "grid_wpt_item_buttons.hpp"
#include "grid_wpt_item_table.hpp"
#include "grid_wpt_replaced_items.hpp"

namespace grid_wpt {
inline std::optional<std::string> item_host(const Request& r, const std::string& source) {
  if (r.property == "canvas-item") return canvas_item(r, source);
  if (r.property == "empty-svg-item") return empty_svg_item(r, source);
  if (r.property == "item-display") return display_items(r, source);
  if (r.property == "toggle-left") return toggle_left(r, source);
  if (r.property == "item-text") return item_text(r);
  if (r.property == "item-scroll") return scroll_item_panel(r);
  if (r.property == "item-buttons") return item_buttons(r);
  if (r.property == "item-flex") return item_flex(r);
  if (r.property == "item-table") return item_table(r);
  if (r.property == "item-resize" || r.property == "item-block") return item_resize(r);
  if (r.property == "item-space" || r.property == "item-outline" || r.property == "item-subblock")
    return item_frame(r);
  return {};
}

} // namespace grid_wpt
