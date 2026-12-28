#pragma once
#include "grid_wpt_fieldset.hpp"
#include "grid_wpt_item_hosts.hpp"
#include "grid_wpt_model_blocks.hpp"
#include "grid_wpt_shrinkwrap.hpp"
#include "grid_wpt_baseline_panels.hpp"
#include "grid_wpt_gutter_panel.hpp"
#include "grid_wpt_first_text.hpp"
#include "grid_wpt_image_hosts.hpp"
#include "grid_wpt_external_hosts.hpp"
#include "grid_wpt_flex_diagram.hpp"
#include "grid_wpt_table.hpp"
#include "grid_wpt_scroll_dispatch.hpp"
#include "grid_wpt_pages.hpp"
#include "grid_wpt_abspos.hpp"
#include "grid_wpt_lane_position_host.hpp"
#include "grid_wpt_algorithm.hpp"
#include "grid_wpt_alignment.hpp"
#include "grid_wpt_definition_programs.hpp"
#include "grid_wpt_svg_observers.hpp"
namespace grid_wpt {
inline std::optional<std::string> host_layout(const Request& r, const std::string& source) {
  if (r.property == "svg-observers") return crash_svg_observers(r);
  if (r.property.starts_with("definition-")) return definition_program(r);
  if (r.property == "fieldset-crash") return fieldset_crash(r);
  if (r.property.starts_with("algorithm-")) return algorithm_layout(r, source);
  if (r.property.starts_with("alignment-")) return alignment_layout(r, source);
  if (auto item = item_host(r, source)) return item;
  if (r.property.starts_with("model-")) return model_blocks(r);
  if (r.property.starts_with("shrink-")) return shrinkwrap(r, source);
  if (r.property == "baseline-columns") return baseline_columns(r);
  if (r.property == "baseline-grid" || r.property == "baseline-inline") return baseline_panel(r, source);
  if (r.property == "gutter-panel") return gutter_panel(r);
  if (r.boxes.front().get("fieldset_host") || r.boxes.front().get("button_host")) return fieldset_panel(r);
  if (auto result = image_host(r, source)) return result;
  if (r.property.starts_with("external-")) return external_host(r);
  if (r.property == "flex-diagram") return flex_diagram(r, build_item);
  if (r.property == "table-item" || r.property == "table-cell-crash") return table_layout(r);
  if (r.property == "print-grid") return print_grid(r);
  if (r.property == "column-crash") return tall_column(r);
  if (r.property.starts_with("abspos-")) return absolute_program(r, source);
  if (lane_position_request(r)) return lane_position_host(r, source);
  if (r.property == "first-line-height") return first_line_bounds(r);
  if (r.property == "first-text-grid" || r.property == "first-text-float") return first_text_paint(r, source);
  return scroll_host(r, source);
}
} // namespace grid_wpt
