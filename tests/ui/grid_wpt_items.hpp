#pragma once

#include "cgpui/ui/element_grid.hpp"
#include "grid_wpt_atomic_baselines.hpp"
#include "grid_wpt_images.hpp"
#include "grid_wpt_style.hpp"
#include "grid_wpt_subgrid_baselines.hpp"
#include "grid_wpt_block_hosts.hpp"
#include "grid_wpt_controls.hpp"
#include "grid_wpt_first_line.hpp"
#include "grid_wpt_labels.hpp"
#include "grid_wpt_flex.hpp"
#include "grid_wpt_float_pair.hpp"
#include "grid_wpt_table.hpp"
#include "grid_wpt_table_rows.hpp"

namespace grid_wpt {
inline cgpui::AnyElement build_item(const Request& r, std::size_t& i, Images& images) {
  using namespace cgpui;
  const auto& child = r.boxes.at(i++);
  AnyElement e;
  if (is_image_box(child)) e = images.make(child, style_for(child), r.kind == "reftest");
  else if (child.get("text_input")) e = empty_input(r, child);
  else if (child.get("range_input")) e = range_input(r, child);
  else if (child.get("baseline_run_em")) e = std::make_unique<SubgridBaselineRun>(child);
  else if (child.get("float_pair")) e = std::make_unique<FloatPair>(child);
  else if (child.get("float_anchor")) e = std::make_unique<FloatAnchor>(child, build_item(r, i, images));
  else if (child.get("paint_first_line")) {
    if (r.kind != "reftest" || child.values.contains("child_count") || child.get("paint_label"))
      throw std::runtime_error("expected transparent first-line text");
    const GridTextScope path[]{line_scope(r.boxes.front(), true), line_scope(child, false)};
    e = first_line_label(child, path);
  } else if (child.values.contains("text_char_0")) e = measured_label(r, child);
  else if (child.get("fixed_table")) e = std::make_unique<TableItem>(child, r, i);
  else if (child.get("table_rows")) e = std::make_unique<AhemBox>(table_metrics(child), style_for(child));
  else if (child.get("inline_atom_em")) e = std::make_unique<AhemBox>(atomic_metrics(child), style_for(child));
  else if (child.get("flex_count")) e = std::make_unique<AhemBox>(flex_metrics(child), style_for(child));
  else if (child.get("inline_anchor") || child.get("block_anchor") || child.get("percent_host") ||
           child.get("relative_host") || child.get("block_grid_host") || child.get("item_position_host"))
    e = block_host(child, [&] { return build_item(r, i, images); });
  else if (child.values.contains("child_count")) {
    auto node = std::make_unique<GridElement>(
        checked(parse_grid_template(child.tracks, r.context)), StyleState{.base = style_for(child)});
    if (child.get("static_grid_item")) node->set_static_grid_item(true);
    for (int j = 0; j < child.get("child_count"); ++j)
      node->children().push_back(build_item(r, i, images));
    e = std::move(node);
  } else if (child.values.contains("max_content")) e = std::make_unique<AhemBox>(child, style_for(child));
  else e = std::make_unique<StyledElement>(style_for(child));
  configure(*e, child, checked(parse_grid_placement(child.css, r.context)));
  return e;
}

} // namespace grid_wpt
