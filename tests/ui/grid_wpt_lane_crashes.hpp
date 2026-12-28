#pragma once

#include "cgpui/ui/grid_css_variables.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"
#include "cgpui/ui/grid_lane_subgrid.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/element_tree.hpp"
#include "cgpui/ui/grid_tree_style.hpp"
#include "grid_wpt_style.hpp"

#include <algorithm>

namespace grid_wpt {

// Both shared and non-shared axes must be processed on the actual child
// template. Empty boxes synthesize an inline-axis baseline from their
// zero-size border box. The sibling subgrid must also export baselines.
inline void nested_lane_crash(const Request& r) {
  using namespace cgpui;
  const auto outer = checked(parse_grid_template(r.css, r.context));
  auto context = r.context;
  context.profile = GridCssProfile::non_lanes;
  if (r.boxes.size() < 2 || r.boxes.size() > 3 || r.boxes.back().get("child_count", -1) != 0)
    throw std::runtime_error("expected a single empty nested grid");
  const GridElement nested(checked(parse_grid_template(r.boxes.back().tracks, context)));
  std::vector<GridLaneItem> items;
  if (r.boxes.size() == 3) {
    const auto p = checked(parse_grid_placement(r.boxes[1].css, context));
    if (p.justify_self != GridAlign::baseline || p.align_self != GridAlign::baseline)
      throw std::runtime_error("missing first baseline trigger");
    const StyledElement leaf(Style{});
    const auto size = leaf.layout({}).size;
    items.push_back({p, size.width, size.width, -1, size.height, GridLaneBaseline{size.width / 2}});
  }
  const GridLaneSubgrid child[]{{items.size(), nested}};
  items.push_back({});
  const auto result = checked(layout_grid_lane_subgrids(outer, items, {.intrinsic=true}, child));
  if (result.children.size() != 1 || result.children.front().rows.subgrid ||
      result.children.front().columns.subgrid != nested.grid_template().subgrid_columns)
    throw std::runtime_error("wrong-axis subgrid trigger did not lay out");
  (void)nested.block_baseline();
  (void)nested.block_baseline(true);
  for (std::size_t i = 0; i < items.size(); ++i)
    (void)checked(grid_lane_margin_box(outer, result.lanes, i, items[i].placement, {}));
}

inline void lane_auto_fit_crash(const Request& r) {
  using namespace cgpui;
  std::vector<std::unique_ptr<GridElement>> grids;
  std::vector<const Box*> frames;
  for (std::size_t i = 1; i < r.boxes.size();) {
    const auto& b = r.boxes[i++];
    frames.push_back(&b);
    auto node = std::make_unique<GridElement>(checked(parse_grid_template(b.tracks, r.context)));
    if (b.get("child_count", -1) == 1 && i < r.boxes.size()) {
      const auto& child = r.boxes[i++];
      auto element = std::make_unique<StyledElement>(style_for(child));
      configure(*element, child, checked(parse_grid_placement(child.css, r.context)));
      node->children().push_back(std::move(element));
    } else if (b.get("child_count", -1) != 0) throw std::runtime_error("unexpected lane children");
    grids.push_back(std::move(node));
  }
  if (grids.size() != 6 || !frames.back()->get("remove_first") || !grids.back()->child())
    throw std::runtime_error("missing auto-fit mutation target");
  for (bool update : {false, true}) {
    if (update) grids.back()->children().clear();
    for (std::size_t i = 0; i < grids.size(); ++i) {
      auto& node = *grids[i];
      const auto& grid = node.grid_template();
      const auto& b = *frames[i];
      auto* child = node.child();
      const bool absolute = child && child->position() == Position::absolute;
      if (absolute != bool(b.get("relative")) || (child && !absolute) != bool(!update && b.get("remove_first")))
        throw std::runtime_error("incorrect auto-fit flow participation");
      std::vector<GridLaneItem> items;
      if (child && !absolute) items.push_back({child->grid_placement()});
      float width = b.get("width", -1);
      if (b.values.contains("float_room")) {
        const auto intrinsic = checked(layout_grid_lanes(grid, items, {.intrinsic=true}));
        width = std::min(intrinsic.grid_size, b.get("float_room"));
      }
      const auto layout = checked(layout_grid_lanes(grid, items, {.available=width}));
      node.set_layout_bounds({{}, {layout.grid_size, layout.stacking_size}});
      if (absolute) {
        const auto cb = checked(grid_lane_containing_block(grid, layout, child->grid_placement()));
        const auto size = child->layout({.constraints = {.max_size=cb.size}}).size;
        child->place_layout({cb.origin, size});
      } else if (child) {
        const Size size{layout.areas.at(0).grid_size, 0};
        (void)child->layout({.constraints = {size, size}});
        child->place_layout(checked(grid_lane_margin_box(grid, layout, 0, child->grid_placement(), size)));
      }
    }
  }
}

// The target is an ordinary div with one entry in its style map.
// Invalid single keywords still pass through the setter and must not
// corrupt the live declaration or prevent the next write being attempted.
inline void lane_direction_writes(const Request& r) {
  using namespace cgpui;
  ElementTree tree;
  const auto id = tree.set_root(std::make_unique<StyledElement>(Style{}));
  const GridComputedStyle live(tree, id);
  std::istringstream input(r.to);
  std::string word, prior;
  int count = 0;
  while (input >> word) {
    ++count;
    if (word.find_first_not_of("abcdefghijklmnopqrstuvwxyz-") != std::string::npos)
      throw std::runtime_error("invalid CSS keyword");
    const auto write = set_grid_style(tree, id, {"grid-lanes-direction:" + word, r.context});
    const bool valid = word == "row" || word == "column" || word == "normal";
    if (valid) prior = word;
    if (valid != bool(write) || prior.empty() || checked(live.value("grid-lanes-direction")) != prior)
      throw std::runtime_error("incorrect live lane keyword assignment");
  }
  if (count != 5) throw std::runtime_error("incomplete lane keyword program");
}

inline std::string lane_crash(const Request& r) {
  using namespace cgpui;
  if (r.property == "lane-nested") nested_lane_crash(r);
  else if (r.property == "lane-direction-writes") lane_direction_writes(r);
  else if (r.property == "lane-auto-fit") lane_auto_fit_crash(r);
  else if (r.property == "bound-template" && r.boxes.size() == 2) {
    const auto grid = checked(parse_grid_bound_template(r.css, r.to, r.context));
    const auto& leaf = r.boxes[1];
    const auto w = leaf.get("width", -1);
    const GridLaneItem items[]{{{}, w, w, w, leaf.get("height")}};
    (void)checked(layout_grid_lanes(grid, items, {.available=r.boxes.front().get("width", -1)}));
  } else throw std::runtime_error("unrecognized lane crash host");
  return {};
}

} // namespace grid_wpt
