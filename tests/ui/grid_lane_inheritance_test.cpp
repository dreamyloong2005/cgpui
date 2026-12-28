#include "cgpui/ui/grid_lane_inheritance.hpp"
#include "cgpui/ui/grid_css.hpp"
#include "cgpui/ui/element_grid.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace cgpui;

GridTemplate lanes(std::string_view css) {
  return parse_grid_template(css, {.profile=GridCssProfile::lanes}).value();
}

void resize() {
  const auto root = lanes("display:grid-lanes;grid-template-rows:100px 200px [split] 300px");
  const auto sub = lanes("display:grid-lanes;grid-template-rows:subgrid [local];row-gap:25%");
  const GridLaneItem children[]{{parse_grid_placement("grid-row:2 / span 2").value()}};
  const GridLaneItem leaves[]{{parse_grid_placement("grid-row:split").value()}};
  const auto parent = layout_grid_lanes(root, children, {.intrinsic=true}).value();
  for (float scrollbar : {16.F, 0.F, 16.F}) {
    const auto out = layout_inherited_grid_lanes(root, parent, 0, sub, leaves,
                                                 {.bottom=scrollbar}).value();
    const float height = 500 - scrollbar;
    if (out.grid_size != height || out.track_gap != height / 4 ||
        out.areas[0].track != 1 || out.areas[0].grid_size != 300 - scrollbar - height / 8 ||
        out.tracks.resolved_css() != "subgrid [local] [] []")
      throw std::runtime_error("stale subgrid size, name or percentage gutter");
  }
  if (layout_inherited_grid_lanes(root, parent, 1, sub, leaves, {}) ||
      layout_inherited_grid_lanes(root, parent, 0, root, leaves, {}) ||
      layout_inherited_grid_lanes(root, parent, 0, sub, leaves, {.top=-1}))
    throw std::runtime_error("invalid inherited lane geometry");
}

void standalone_columns() {
  const auto grid = lanes("display:grid-lanes;grid-template-rows:100px 200px");
  const auto sub = lanes("display:grid-lanes;grid-template-rows:subgrid");
  const GridLaneItem all[]{{parse_grid_placement("grid-row:1 / -1").value()}};
  const auto parent = layout_grid_lanes(grid, all, {.intrinsic=true}).value();
  const GridLaneItem row[]{{parse_grid_placement("grid-row:2").value()}};
  GridElement child(parse_grid_template("display:grid;grid-template-rows:subgrid;"
                                        "grid-template-columns:auto 10px").value());
  auto leaf = std::make_unique<StyledElement>(Style{});
  leaf->set_grid_placement(parse_grid_placement("aspect-ratio:1;min-width:0;min-height:0").value());
  child.children().push_back(std::move(leaf));
  for (float edge : {10.F, 1.F, 0.F}) {
    const auto nested = layout_inherited_grid_lanes(grid, parent, 0, sub, row, {.bottom=edge}).value();
    const auto placed = layout_grid_lane_subgrid_child(sub, nested, {0, child}).value();
    if (placed.box.size.width != 210 - edge || placed.rows.sizes != std::vector<float>{200 - edge} ||
        layout_grid_lane_subgrid_child(sub, nested, {1, child}))
      throw std::runtime_error("standalone columns must use current inherited rows");
    LayoutInput input;
    input.constraints.max_size.width = 100;
    const auto narrow = layout_grid_lane_subgrid_child(sub, nested, {0, child, input}).value();
    if (narrow.columns.sizes != std::vector<float>{90, 10})
      throw std::runtime_error("an explicit zero minimum must permit a narrower standalone axis");
  }
}

void orthogonal_stacking() {
  const auto root = lanes("display:grid-lanes;grid-template-columns:40px auto");
  GridLaneItem items[]{{parse_grid_placement("grid-column:1").value(), 40, 40, 40, 60}, {}};
  for (auto mode : {"vertical-rl", "vertical-lr"}) {
    auto css = std::string("display:grid;grid:subgrid / auto;writing-mode:") + mode;
    GridElement sub(parse_grid_template(css).value(), {.base={.overflow=Overflow::hidden}});
    auto& leaf = sub.children().emplace_back(std::make_unique<StyledElement>(Style{}));
    leaf->set_grid_placement(parse_grid_placement("height:100%;aspect-ratio:2 / 1").value());
    const GridLaneSubgrid children[]{{1, sub}};
    for (float w : {120.F, 200.F, 90.F}) {
      const auto out = layout_grid_lane_subgrids(root, items, {.available=w}, children).value();
      const float breadth = w-40;
      if (out.lanes.areas.at(1).track != 1 || out.children.at(0).columns.sizes != std::vector<float>{breadth/2} ||
          out.children.at(0).box.size.height != breadth/2 || leaf->layout_bounds().value().size.width != breadth)
        throw std::runtime_error("orthogonal ratio must use the current auto-placed row, not the first lane");
    }
  }
}

void projected_rows() {
  const auto root = lanes("display:grid-lanes;grid-template-rows:repeat(3, min-content)");
  const auto shared = lanes("display:grid-lanes;grid-template-rows:subgrid");
  GridElement child(shared, {.base={.padding={.top=3, .bottom=7}}});
  auto& leaf = child.children().emplace_back(std::make_unique<StyledElement>(
      Style{.preferred_size={10, 30}}));
  GridLaneItem items[]{{parse_grid_placement("grid-row:1 / -1").value()}};
  const GridLaneSubgrid children[]{{0, child}};
  const auto rows = [&] {
    return layout_grid_lane_subgrids(root, items, {.intrinsic=true}, children).value().lanes.tracks.sizes;
  };
  if (rows() != std::vector<float>{40, 40, 40})
    throw std::runtime_error("auto lane item must contribute to all rows with both potential edges");
  leaf->set_grid_placement(parse_grid_placement("grid-row:1").value());
  if (rows() != std::vector<float>{33, 0, 7})
    throw std::runtime_error("explicit lane item must not project to other rows");
  items[0].placement = parse_grid_placement("grid-row:span 2").value();
  if (rows() != std::vector<float>{33, 33, 33})
    throw std::runtime_error("an auto subgrid preserves an explicit descendant's actual edge");
}

void projection_budget() {
  const auto root = lanes("display:grid-lanes;grid-template-rows:repeat(9000,min-content)");
  GridElement child(lanes("display:grid-lanes;grid-template-rows:subgrid"));
  auto& leaf = child.children().emplace_back(std::make_unique<StyledElement>(Style{}));
  leaf->set_grid_placement(parse_grid_placement("grid-row:span 4500").value());
  GridLaneItem items[]{{parse_grid_placement("grid-row:1 / -1").value()}};
  const GridLaneSubgrid children[]{{0, child}};
  const auto attempt = layout_grid_lane_subgrids(root, items, {.intrinsic=true}, children);
  if (attempt || attempt.error().message != "excessive grid-lanes sizing expansion")
    throw std::runtime_error("virtual subgrid projection must reject an excessive span product");
}

void nested() {
  const auto grid = lanes("display:grid-lanes;grid-template-columns:50px 80px;gap:10px");
  const auto rtl = lanes("display:grid-lanes;grid-template-columns:subgrid;direction:rtl;gap:20px");
  const auto vertical = lanes("display:grid-lanes;grid-template-rows:subgrid;writing-mode:vertical-lr");
  const GridLaneItem both[]{{parse_grid_placement("grid-column:1 / -1").value()}};
  const auto parent = layout_grid_lanes(grid, both, {.intrinsic=true}).value();
  const auto sub = layout_inherited_grid_lanes(grid, parent, 0, rtl, both, {.right=2,.left=4}).value();
  const auto inner = layout_inherited_grid_lanes(rtl, sub, 0, vertical, {}, {}).value();
  if (sub.tracks.sizes != std::vector<float>{73,41} ||
      inner.tracks.sizes != std::vector<float>{41,73} || inner.track_gap != 20)
    throw std::runtime_error("reversed inherited tracks or distributed gap");
}

void grid_parent() {
  auto t = lanes("display:grid-lanes;grid-template-columns:subgrid [local];column-gap:6px");
  GridElement parent(parse_grid_template("grid-template-columns:30px [p] 60px;gap:10px").value());
  auto child = std::make_unique<GridElement>(t);
  child->set_grid_placement(parse_grid_placement("grid-column:1 / -1").value());
  parent.children().push_back(std::move(child));
  auto result = parent.layout_grid({});
  auto& frame = result.subgrids.at(0);
  const GridLaneItem items[]{{parse_grid_placement("grid-column:p").value(), 0, 0, 0, 10},
                             {parse_grid_placement("grid-column:local").value(), 0, 0, 0, 15}};
  auto packed = layout_subgridded_grid_lanes(t, frame, items).value();
  if (packed.tracks.resolved_css() != "subgrid [local] [] []" ||
      packed.areas.at(0).grid_offset != 38 || packed.areas.at(0).grid_size != 62 ||
      packed.areas.at(1).grid_offset != 0 || packed.areas.at(1).grid_size != 32 ||
      layout_subgridded_grid_lanes(t, result, items))
    throw std::runtime_error("ordinary grid assigned tracks, names or gap lost");
  auto invalid = frame;
  invalid.columns.offsets.clear();
  if (layout_subgridded_grid_lanes(t, invalid, items))
    throw std::runtime_error("missing inherited track offsets accepted");
  invalid = frame;
  invalid.columns.offsets.front() = std::numeric_limits<float>::quiet_NaN();
  if (layout_subgridded_grid_lanes(t, invalid, items))
    throw std::runtime_error("invalid inherited track offset accepted");
  frame.columns.sizes.pop_back();
  if (layout_subgridded_grid_lanes(t, frame, items))
    throw std::runtime_error("truncated inherited track snapshot accepted");

  auto independent = lanes("display:grid-lanes;grid-template-rows:subgrid [a] [b];contain:layout");
  const GridLaneItem automatic[]{{}};
  const auto rows = layout_grid_lanes(independent, automatic, {.available=64}).value();
  if (rows.columns || rows.tracks.resolved_css() != "64px")
    throw std::runtime_error("contained subgrid must revert to an independent axis without names");
}
} // namespace

int main() {
  try {
    resize();
    standalone_columns();
    orthogonal_stacking();
    projected_rows();
    projection_budget();
    nested();
    grid_parent();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
