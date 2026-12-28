#pragma once
#include "grid_wpt_editing.hpp"
#include "grid_wpt_protocol.hpp"
#include "grid_wpt_paused_tracks.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/grid_css_variables.hpp"
#include "grid_wpt_items.hpp"
#include "grid_wpt_host_dispatch.hpp"
#include "grid_wpt_inline_line.hpp"
#include "grid_wpt_inline_strips.hpp"
#include "grid_wpt_baseline.hpp"
#include "grid_wpt_paint.hpp"
#include "grid_wpt_lane_hosts.hpp"
#include "grid_wpt_lane_placement.hpp"
#include "grid_wpt_lane_canvas.hpp"
#include "grid_wpt_contained_panels.hpp"
#include "grid_wpt_content_flow.hpp"
#include "grid_wpt_image_change.hpp"
#include "grid_wpt_relayout_height.hpp"
#include "grid_wpt_relayout_edges.hpp"
#include "grid_wpt_position_updates.hpp"
#include "grid_wpt_relayout_size.hpp"
#include "grid_wpt_block_edit.hpp"
#include "grid_wpt_subgrid_ratios.hpp"
#include "grid_wpt_outlines.hpp"
#include "grid_wpt_crash_mutations.hpp"
#include "grid_wpt_crash_content.hpp"
#include "grid_wpt_track_frame.hpp"
#include "grid_wpt_counter_frames.hpp"
#include "grid_wpt_formatting_context.hpp"

namespace grid_wpt {

inline std::string layout(const Request& r, const std::string& source) {
  using namespace cgpui;
  if (!r.boxes.empty() && r.boxes.front().values.contains("empty_editable"))
    return layout(editing_host(r), source);
  if (r.property == "content-flow") return content_flow(r);
  if (r.property == "inline-strips") return inline_strips(r);
  if (r.property == "counter-frames") return counter_frames(r);
  if (r.property == "lane-canvas") return lane_canvas(r, source);
  if (r.property == "contained-panel") return contained_panel(r, source);
  if (!r.boxes.empty() && r.boxes.front().get("lane_native_ch")) return layout(lane_units(r), source);
  if (auto value = host_layout(r, source)) return std::move(*value);
  if (r.kind == "crash" && r.property == "nested-flex") return crash_nested_flex(r);
  const auto& b = r.boxes.front();
  if (b.get("formatting_context")) return formatting_context(r, source);
  if (is_image_box(b)) throw std::runtime_error("image cannot be a grid root");
  const bool live_tree = b.get("ordinary_grid_root") || b.get("lane_tree");
  if ((r.context.profile == GridCssProfile::lanes && !live_tree) || b.get("lane_subgrid"))
    return lane_host(r, source, build_item);
  GridElement root(r.kind == "crash" && r.property == "bound-template"
      ? checked(parse_grid_bound_template(source, r.to, r.context)) : paint_template(r, source),
      {.base = style_for(b)});
  configure(root, b, {});
  if (r.property == "insert-absolute") return insert_absolute(r, root);
  if (r.kind == "crash" && r.property == "grid-reflow") return crash_grid_reflow(r, root, build_item);
  if (r.kind == "crash" && r.property == "content-crash") return crash_content(r, root);
  // An unregistered mutation must not degrade to a static layout and
  // report success merely because the initial Grid did not crash.
  if (r.kind == "crash" && !r.property.empty() && r.property != "bound-template" &&
      r.property != "grid-template-columns" && r.property != "grid-template-rows")
    throw std::runtime_error("unknown Grid crash host");
  Images images;
  for (std::size_t i = 1; i < r.boxes.size();) root.children().push_back(build_item(r, i, images));
  LayoutInput input;
  auto& room = input.constraints.max_size;
  room = {b.get("available_width", room.width), b.get("available_height", room.height)};
  if (b.get("table_cell")) {
    // Single undecorated cell, no siblings; fixed tracks make the Grid's
    // min-content and max-content inline contributions identical.
    if (r.kind != "reftest" || b.values.contains("width"))
      throw std::runtime_error("expected a shrink-wrapped table-cell grid");
    input.constraints.min_size.width = room.width = root.layout({}).size.width;
  }
  GridLayout result;
  if (r.kind == "reftest" && r.property == "image-src") flush_pending_image(root, input);
  if (r.property == "position-update") update_position(r, root, input);
  if (r.property == "repeat-minimum") resize_repeat(root, r, input);
  if (b.get("update_ratios")) update_subgrid_ratios(root, r, input);
  if (r.property == "lane-block-edit") edit_block(root, r, input);
  if (r.property == "nested-item-size") resize_terminal_item(root, r, &input);
  if (r.property == "item-edge-reflow")
    result = relayout_edges(root, r, input);
  else if (r.kind == "geometry" && r.property == "height-swap")
    result = layout_height_swap(root, r);
  else if (r.kind == "geometry" && b.get("ahem_line"))
    layout_ahem_line(root, b.get("ahem_line"), b.get("width"));
  else if (r.kind == "geometry" && b.get("baseline_pair"))
    layout_baseline_pair(root);
  else
    result = root.layout_grid(input);
  if (r.kind == "reftest") {
    if (r.property == "follow-first-item") follow_first_item(root, r);
    translate_paint(root, r);
    if (r.property == "grid-outlines") return outline_matrix(r, root);
    if (b.get("body_strut")) align_inline_grid(root);
    if (r.property == "track-frame") return track_frame(r, root, images, result);
    return framed_paint(r, root, images);
  }
  if (r.kind == "resolved") {
    if (r.property == "grid-template-columns") return result.columns.resolved_css();
    if (r.property == "grid-template-rows") return result.rows.resolved_css();
    if (r.property == "grid-template") return checked(result.resolved_template_css(root.grid_template()));
    if (r.property == "grid") return checked(result.resolved_grid_css(root.grid_template()));
    throw std::runtime_error("unknown resolved property");
  }
  if (b.get("measure_scroll") && (b.get("ahem_line") || b.get("baseline_pair")))
    throw std::runtime_error("no scroll snapshot for inline hosts");
  if (r.property == "scroll-frame") return measure_scroll_frame(b, root) + measured_bounds(root);
  return b.get("measure_scroll") ? measured_bounds(root, result.scroll_size) : measured_bounds(root);
}

} // namespace grid_wpt
