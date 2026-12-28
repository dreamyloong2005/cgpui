#pragma once

#include "grid_wpt_protocol.hpp"
#include "grid_wpt_bounds.hpp"
#include "grid_wpt_images.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "grid_wpt_style.hpp"
#include "cgpui/ui/grid_lane_subgrid.hpp"

namespace grid_wpt {

inline std::string lane_feedback(const Request& r, const std::string& source,
    cgpui::AnyElement (*build)(const Request&, std::size_t&, Images&)) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  if ((r.kind != "resolved" && r.kind != "geometry") || r.context.profile != GridCssProfile::lanes ||
      (r.property != "grid-template-columns" && r.property != "grid-template-rows"))
    throw std::runtime_error("expected a resolved Grid Lanes track list");
  const auto parent = checked(parse_grid_template(source, r.context));
  const bool cols = !b.get("lane_rows");
  const auto* axis = cols ? "width" : "height";
  const auto* cross = cols ? "height" : "width";
  GridLaneOptions options{.columns = cols, .available = b.get(axis),
                          .intrinsic = !b.values.contains(axis)};
  if (b.values.contains(cross)) options.stacking_extent = b.get(cross);
  std::vector<GridLaneItem> items;
  std::vector<GridLaneSubgrid> children;
  Images images;
  std::vector<AnyElement> nodes;
  auto tree = r;
  tree.context.profile = GridCssProfile::non_lanes;
  for (std::size_t index = 1; index < r.boxes.size();) {
    const auto& box = r.boxes[index];
    auto& node = nodes.emplace_back(build(tree, index, images));
    const auto* nested = dynamic_cast<const GridElement*>(node.get());
    if (nested) children.push_back({items.size(), *nested});
    else if (!box.values.contains(axis) || !box.values.contains(cross))
      throw std::runtime_error("expected a definite item or a subgrid");
    const float length = box.get(axis);
    items.push_back({checked(parse_grid_placement(box.css, r.context)),
                     length, length, length, box.get(cross)});
  }
  if (children.empty()) throw std::runtime_error("no subgrid to measure");
  const auto result = checked(layout_grid_lane_subgrids(parent, items, options, children));
  const bool read_columns = r.property == "grid-template-columns";
  if (r.kind == "geometry") {
    if (cols != read_columns || nodes.size() != 1 || r.to.empty() ||
        children.front().element.children().size() != 1 || options.intrinsic)
      throw std::runtime_error("expected one full-span subgrid and a changed parent template");
    // Force the initial placement. Reuse the same GridElement and its
    // descendant when the inherited line names change.
    const auto initial = result.children.front().box.size;
    items.front().stacking_size = cols ? initial.height : initial.width;
    GridElement root(checked(parse_grid_template(r.to, r.context)));
    const auto update = checked(layout_grid_lane_subgrids(root.grid_template(), items, options, children));
    const auto& area = update.lanes.areas.front();
    const auto stack = options.stacking_extent.value_or(update.lanes.stacking_size);
    root.set_layout_bounds({{}, cols ? Size{options.available, stack} : Size{stack, options.available}});
    const auto origin = cols ? Point{area.grid_offset, area.stacking_offset}
                             : Point{area.stacking_offset, area.grid_offset};
    nodes.front()->place_layout({origin, update.children.front().box.size});
    root.children().push_back(std::move(nodes.front()));
    return measured_bounds(root);
  }
  if (b.get("lane_child_getter")) {
    if (children.size() != 1) throw std::runtime_error("ambiguous subgrid getter");
    const auto& child = result.children.front();
    return (read_columns ? child.columns : child.rows).resolved_css();
  }
  if (cols != read_columns) throw std::runtime_error("expected a shared axis read");
  return result.lanes.tracks.resolved_css();
}

} // namespace grid_wpt
