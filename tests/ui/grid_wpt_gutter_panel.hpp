#pragma once

#include "grid_wpt_fieldset.hpp"
#include "cgpui/ui/grid_subgrid_scroll.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"
#include "cgpui/ui/grid_lane_subgrid.hpp"

namespace grid_wpt {

inline cgpui::GridLayout gutter_lanes(cgpui::GridElement& root, cgpui::GridElement& grid, bool rows) {
  using namespace cgpui;
  const auto& t = root.grid_template();
  const auto& host = *root.children().front();
  const auto p = host.grid_placement();
  const bool width = rows != (t.writing_mode == GridWritingMode::horizontal_tb);
  const auto natural = host.layout({}).size;
  const auto room = root.style().preferred_size;
  const float available = width ? room.width : room.height;
  const float stacking = width ? natural.height : natural.width;
  const GridLaneItem item[]{{p, 0, 0, -1, stacking}};
  const GridLaneSubgrid child[]{{0, grid}};
  auto assigned = checked(layout_grid_lane_subgrids(t, item,
      {.columns=!rows, .available=available, .intrinsic=available == 0}, child));
  auto& lanes = assigned.lanes;
  auto& layout = assigned.children.at(0);
  auto box = checked(grid_lane_margin_box(t, lanes, 0, p, layout.box.size));
  const auto& b = root.style().border_width;
  box.origin.x += b.left;
  box.origin.y += b.top;
  const float w = width ? lanes.grid_size : lanes.stacking_extent;
  const float h = width ? lanes.stacking_extent : lanes.grid_size;
  root.set_layout_bounds({{}, {w + b.left + b.right, h + b.top + b.bottom}});
  // The L3 measurement API receives the anonymous Grid itself. Attach
  // its retained snapshot to the placed fieldset before painting.
  if (&host != &grid) host.set_layout_bounds({{}, layout.box.size});
  host.place_layout(box);
  return std::move(layout);
}

inline std::string gutter_panel(const Request& r) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() != 3 || r.boxes[1].get("child_count") != 1)
    throw std::runtime_error("expected one scrollable subgrid");
  const auto& b = r.boxes.front();
  const auto& item = r.boxes[1];
  GridElement root(checked(parse_grid_template(r.css, r.context)), {.base=style_for(b)});
  auto t = checked(parse_grid_template(item.tracks, r.context));
  const auto code = item.values.at("overflow_mode");
  const auto mode = code == 0 ? GridOverflow::automatic : code == 1 ? GridOverflow::scroll : GridOverflow::hidden;
  const Size bars{b.values.at("bar_width"), b.values.at("bar_height")};
  const auto port = checked(reserve_subgrid_scrollbars(t, style_for(item), {mode, mode, bars}, item.get("stable")));
  Images images;
  std::size_t i = 2;
  std::vector<AnyElement> children;
  children.push_back(build_item(r, i, images));
  GridElement* grid;
  auto& host = root.children().emplace_back();
  if (item.get("fieldset")) {
    auto field = std::make_unique<GridFieldsetElement>(t, port.style, std::move(children));
    grid = &field->content();
    host = std::move(field);
  } else {
    auto direct = std::make_unique<GridElement>(t, StyleState{.base=port.style}, std::move(children));
    grid = direct.get();
    host = std::move(direct);
  }
  configure(*host, item, checked(parse_grid_placement(item.css, r.context)));
  const bool rows = b.get("shared_rows");
  GridLayout layout;
  if (b.get("outer_lanes")) layout = gutter_lanes(root, *grid, rows);
  else {
    LayoutInput input;
    input.constraints.max_size.width = b.values.at("available_width");
    auto result = root.layout_grid(input);
    if (result.subgrids.size() != 1) throw std::runtime_error("lost shared subgrid");
    layout = std::move(result.subgrids.front());
  }
  if (!(rows ? layout.rows : layout.columns).subgrid ||
      layout.scroll_size.width != layout.box.size.width || layout.scroll_size.height != layout.box.size.height)
    throw std::runtime_error("unshared tracks or unexpected overflow inside a gutter panel");
  const auto bounds = host->layout_bounds().value();
  const auto leaf = grid->children().at(0)->layout_bounds().value();
  const auto& c = layout.content;
  const Point start{bounds.origin.x + c.origin.x, bounds.origin.y + c.origin.y};
  if (leaf.origin.x < start.x || leaf.origin.y < start.y ||
      leaf.origin.x + leaf.size.width > start.x + c.size.width ||
      leaf.origin.y + leaf.size.height > start.y + c.size.height)
    throw std::runtime_error("subgrid child painted over a scrollbar");
  const auto size = root.layout_bounds().value().size;
  std::ostringstream out;
  out << std::setprecision(9) << start.x << ' ' << start.y << ' ' << c.size.width << ' ' << c.size.height
      << ' ' << port.horizontal << ' ' << port.vertical << " | " << size.width << ' ' << size.height
      << " 0 : " << paint(root, images);
  return out.str();
}

} // namespace grid_wpt
