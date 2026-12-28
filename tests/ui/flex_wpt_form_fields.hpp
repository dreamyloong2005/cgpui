#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/ui/grid_placement.hpp"

namespace flex_wpt {

struct FormFields {
  grid_wpt::Box data;
  bool button = false, fieldset = false, input_button = false, pending_image = false;
  bool flow_root = false, quirks = false;

  bool set(std::string_view key, float value) {
    if (key == "flex_button") button = value != 0;
    else if (key == "flow_root") flow_root = value != 0;
    else if (key == "quirks") quirks = value != 0;
    else if (key == "fieldset") fieldset = value != 0;
    else if (key == "input_button") input_button = value != 0;
    else if (key == "pending_image") pending_image = value != 0;
    else if (key.starts_with("choice_") || key.starts_with("group_") || key == "empty_button_em" || key == "form_skin" ||
             key == "range_part" || key.starts_with("editor_") || key.starts_with("width_calc_") ||
             key.starts_with("height_calc_") || key == "form_vertical" || key == "range_em")
      data.values[std::string(key)] = value;
    else return false;
    return true;
  }

  void sizes(cgpui::GridItemLimits& limits) const {
    if (data.values.contains("width_calc_percent"))
      limits.width = cgpui::GridItemLimit{data.get("width_calc_pixels"), data.get("width_calc_percent")};
    if (data.values.contains("height_calc_percent"))
      limits.height = cgpui::GridItemLimit{data.get("height_calc_pixels"), data.get("height_calc_percent")};
  }
};

} // namespace flex_wpt
