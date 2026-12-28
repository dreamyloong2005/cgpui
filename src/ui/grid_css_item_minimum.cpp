#include "grid_css_internal.hpp"
#include "grid_css_serialize_internal.hpp"

namespace cgpui::grid_css {

bool item_minimum(Cursor& in, GridPlacement& item, bool width) {
  auto& sizes = item.limits;
  auto& use_max = width ? item.min_width_max_content : item.min_height_max_content;
  auto& use_min = width ? sizes.min_width_min_content : sizes.min_height_min_content;
  auto& floor = width ? sizes.width_floor : sizes.height_floor;
  use_max = in.take("max-content");
  use_min = !use_max && in.take("min-content");
  floor = GridAreaMinimum::none;
  if (use_max || use_min) return true;
  if (in.take("fit-content")) floor = GridAreaMinimum::fit_content;
  else if (in.take("stretch")) floor = GridAreaMinimum::stretch;
  return floor != GridAreaMinimum::none;
}

std::string item_minima_text(const GridPlacement& p) {
  std::string text;
  if (p.min_width_max_content) text += " min-width: max-content;";
  if (p.min_height_max_content) text += " min-height: max-content;";
  if (p.limits.min_width_min_content) text += " min-width: min-content;";
  if (p.limits.min_height_min_content) text += " min-height: min-content;";
  if (p.limits.width_floor == GridAreaMinimum::fit_content) text += " min-width: fit-content;";
  if (p.limits.height_floor == GridAreaMinimum::fit_content) text += " min-height: fit-content;";
  if (p.limits.width_floor == GridAreaMinimum::stretch) text += " min-width: stretch;";
  if (p.limits.height_floor == GridAreaMinimum::stretch) text += " min-height: stretch;";
  return text;
}

} // namespace cgpui::grid_css
