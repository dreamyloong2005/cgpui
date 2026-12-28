#pragma once

#include "cgpui/ui/flex_style.hpp"
#include "cgpui/ui/grid_placement.hpp"
#include "cgpui/ui/style_box.hpp"

#include <string_view>

namespace flex_wpt {

inline bool size_field(cgpui::Style& style, cgpui::FlexItem& item, cgpui::GridItemLimits& limits,
                       std::string_view key, float n) {
  using namespace cgpui;
  if (key == "width") { style.preferred_size.width = n; item.zeros.width = n == 0; }
  else if (key == "height") { style.preferred_size.height = n; item.zeros.height = n == 0; }
  else if (key == "min_width") { style.min_size.width = n; item.zeros.min_width = n == 0; }
  else if (key == "min_height") { style.min_size.height = n; item.zeros.min_height = n == 0; }
  else if (key == "max_width") style.max_size.width = n;
  else if (key == "max_height") style.max_size.height = n;
  else if (key == "width_percent") style.percentage_size.width = n;
  else if (key == "height_percent") style.percentage_size.height = n;
  else if (key == "width_min_content") limits.width_keyword = GridItemSizing::min_content;
  else if (key == "width_max_content") limits.width_keyword = GridItemSizing::max_content;
  else if (key == "height_min_content") limits.height_keyword = GridItemSizing::min_content;
  else if (key == "height_max_content") limits.height_keyword = GridItemSizing::max_content;
  else if (key == "width_stretch") limits.width_keyword = GridItemSizing::stretch;
  else if (key == "height_stretch") limits.height_keyword = GridItemSizing::stretch;
  else if (key == "width_fit_content") limits.width_keyword = GridItemSizing::fit_content;
  else if (key == "height_fit_content") limits.height_keyword = GridItemSizing::fit_content;
  else if (key == "min_width_max_content") item.min_width_max_content = true;
  else if (key == "min_height_max_content") item.min_height_max_content = true;
  else if (key == "min_width_min_content") limits.min_width_min_content = true;
  else if (key == "min_height_min_content") limits.min_height_min_content = true;
  else if (key == "min_width_percent") limits.min_width = GridItemLimit{0, n};
  else if (key == "min_height_percent") limits.min_height = GridItemLimit{0, n};
  else if (key == "max_width_percent") limits.max_width = GridItemLimit{0, n};
  else if (key == "max_height_percent") limits.max_height = GridItemLimit{0, n};
  else if (key == "max_width_min_content") limits.max_width_keyword = GridItemSizing::min_content;
  else if (key == "max_width_max_content") limits.max_width_keyword = GridItemSizing::max_content;
  else if (key == "max_height_min_content") limits.max_height_keyword = GridItemSizing::min_content;
  else if (key == "max_height_max_content") limits.max_height_keyword = GridItemSizing::max_content;
  else if (key == "min_width_fit_content") limits.width_floor = GridAreaMinimum::fit_content;
  else if (key == "min_height_fit_content") limits.height_floor = GridAreaMinimum::fit_content;
  else return false;
  return true;
}

} // namespace flex_wpt
