#pragma once

#include "cgpui/ui/grid_lane_containment.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"
#include "grid_wpt_lanes_measurement.hpp"
#include "grid_wpt_paint.hpp"
#include "grid_wpt_style.hpp"

namespace grid_wpt {

// Resolve actual lane content with the size override and optional concrete
// dimensions. Containment affects sizing, not the visibility of descendants.
inline std::string lane_containment(const Request& r, const std::string& css) {
  using namespace cgpui;
  const auto& outer = r.boxes.front();
  const bool framed = outer.get("max_content_frame") != 0;
  const auto& b = r.boxes.at(framed ? 1 : 0);
  const bool text = r.boxes.back().get("paint_label") != 0;
  if (r.kind != "reftest" || r.boxes.size() != 1u + framed + text || (framed && text) ||
      !b.values.contains("inner_width") || !b.values.contains("inner_height"))
    throw std::runtime_error("unexpected size containment tree");
  const auto tracks = checked(parse_grid_template(css, r.context));
  if (!tracks.lanes || tracks.lanes->display != GridLaneDisplay::block ||
      tracks.writing_mode != GridWritingMode::horizontal_tb)
    throw std::runtime_error("expected a horizontal grid-lanes block");
  auto root = std::make_unique<GridElement>(tracks, StyleState{.base = style_for(b)});
  GridLaneOptions options{.available=b.get("width"), .intrinsic=!b.values.contains("width")};
  if (b.values.contains("height")) options.stacking_extent = b.get("height");
  std::vector<GridLaneItem> items;
  if (text) {
    auto run = r.boxes.back();
    measure_paint_label(run);
    if (options.intrinsic || run.get("max_content") > options.available)
      throw std::runtime_error("expected a single unwrapped contained line");
    items.push_back(lane_contribution(b, run, {}, true));
    root->children().push_back(std::make_unique<AhemBox>(run, style_for(run)));
  }
  auto bounds = checked(layout_size_contained_grid_lanes(
      tracks, items, options, {.width=b.get("inner_width"), .height=b.get("inner_height")}));
  if (b.values.contains("updated_width") || b.values.contains("updated_height")) {
    if (!framed || !b.values.contains("updated_width") || !b.values.contains("updated_height"))
      throw std::runtime_error("incomplete containment mutation");
    root->place_layout({{}, {bounds.grid_size, bounds.stacking_extent}});
    bounds = checked(layout_size_contained_grid_lanes(
        root->grid_template(), items, options, {.width=b.get("updated_width"), .height=b.get("updated_height")}));
  }
  if (!bounds.columns) throw std::runtime_error("expected contained column lanes");
  const auto& edges = root->style().border_width;
  const Size size{bounds.grid_size + edges.left + edges.right,
                  bounds.stacking_extent + edges.top + edges.bottom};
  root->place_layout({{}, size});
  if (text) {
    const auto& a = bounds.areas.at(0);
    auto& line = *root->children().front();
    (void)checked(place_grid_lane_item(tracks, bounds, 0, line, {a.grid_size, a.stacking_size}));
    line.offset_layout({edges.left, edges.top});
  }
  if (!framed) return paint(*root);

  // A max-content block with a single size-contained child. Its content
  // extent is the child's measured border box, not the intrinsic override.
  GridElement frame(GridTemplate::css(), {.base=style_for(outer)});
  const auto& e = frame.style().border_width;
  frame.place_layout({{}, {size.width + e.left + e.right, size.height + e.top + e.bottom}});
  root->offset_layout({e.left, e.top});
  frame.children().push_back(std::move(root));
  return paint(frame);
}

} // namespace grid_wpt
