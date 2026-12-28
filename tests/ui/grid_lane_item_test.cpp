#include "cgpui/ui/grid_css.hpp"
#include "cgpui/ui/grid_lane_item.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace cgpui;

void cyclic_percentages() {
  const auto grid = parse_grid_template("grid-template-columns:3px auto 4px;place-items:start").value();
  const auto check = [&](std::string_view css, float width, float height) {
    const auto item = parse_grid_placement(std::string("grid-column:2;") + std::string(css)).value();
    GridLaneBox boxes[]{{item, {30, 30}, {30, 30}}};
    const auto r = layout_grid_lane_boxes(grid, boxes, {.available=10, .stacking_extent=10}).value();
    if (r.lanes.areas.front().grid_offset != 3 || r.sizes.front().width != width ||
        r.sizes.front().height != height || r.lanes.stacking_size != height)
      throw std::runtime_error(std::string("bad lane contribution: ") + std::string(css));
  };
  check("width:100%;height:100%", 30, 10);
  check("min-width:100%;min-height:100%", 30, 30);
  check("min-width:100%;width:100%;height:100%", 3, 10);
  check("min-width:100%;max-width:100%;max-height:100%", 3, 10);
  check("width:calc(100% + 2px);min-width:calc(100% + 2px);height:calc(100% + 2px)", 5, 12);
  check("width:0;min-height:50%;max-height:10%", 0, 5);
}

void axes() {
  const auto grid = parse_grid_template("grid-template-rows:40px").value();
  GridLaneBox boxes[]{{{}, {20, 10}, {20, 10}}, {{}, {13, 14}, {13, 14}}};
  boxes[1].placement.align_self = GridAlign::start;
  auto r = layout_grid_lane_boxes(grid, boxes, {.columns=false, .available=40}).value();
  if (r.sizes[0].height != 40 || r.sizes[1].height != 14 || r.lanes.areas[1].stacking_offset != 20)
    throw std::runtime_error("grid-axis stretch or row stacking");
  const auto vertical = parse_grid_template("grid-template-columns:20px;writing-mode:vertical-rl").value();
  boxes[0].placement = parse_grid_placement("width:25%;height:calc(50% + 1px)").value();
  r = layout_grid_lane_boxes(vertical, boxes, {.available=20, .stacking_extent=200}).value();
  if (r.sizes[0].width != 50 || r.sizes[0].height != 11 || r.lanes.areas[1].stacking_offset != 50)
    throw std::runtime_error("physical percentage axes in vertical writing");
  r = layout_grid_lane_boxes(vertical, boxes, {.available=20}).value();
  if (r.sizes.front().width != 20) throw std::runtime_error("indefinite stacking percentage");
}

void intrinsic_sizes_and_margins() {
  const auto grid = parse_grid_template("grid-template-columns:60px;justify-items:stretch").value();
  const auto used = [&](std::string_view css, float width, float left) {
    const auto p = parse_grid_placement(css).value();
    const GridLaneBox boxes[]{{p, {20, 10}, {80, 10}}};
    const auto r = layout_grid_lane_boxes(grid, boxes, {.available=60}).value();
    const auto box = grid_lane_margin_box(grid, r.lanes, 0, p, r.sizes.front()).value();
    if (box.size.width != width || box.origin.x != left)
      throw std::runtime_error(std::string("bad lane size or automatic margin: ") + std::string(css));
  };
  used("width:min-content;margin-left:auto", 20, 40);
  used("width:max-content;margin-left:auto", 80, 0);
  used("width:fit-content", 60, 0);
  used("width:stretch;justify-self:start", 60, 0);
  used("width:10px;min-width:min-content;margin-left:auto;margin-right:auto", 20, 20);
  used("margin-left:auto;max-width:25px", 25, 35);
  used("width:120px;max-width:fit-content", 60, 0);
  used("width:120px;max-width:max-content", 80, 0);
  used("max-width:min-content;margin-left:auto", 20, 40);
}

void stacking_stretch() {
  const auto t = parse_grid_template(
      "grid-template-columns:40px 40px;row-gap:5px;align-items:stretch").value();
  GridLaneBox items[]{{parse_grid_placement("grid-column:1").value(), {0, 10}, {10, 10}},
                      {parse_grid_placement("grid-column:2;height:50px").value()},
                      {parse_grid_placement("grid-column:span 2;height:20px").value()}};
  const auto check = [&](bool reverse, float height, float start) {
    const auto r = layout_grid_lane_boxes(t, items, {.available=80, .fill_reverse=reverse}).value();
    if (r.lanes.stacking_size != 75 || r.sizes[0].height != height ||
        r.lanes.areas[0].stacking_offset != start || r.sizes[1].height != 50 ||
        r.lanes.areas[2].stacking_offset != (reverse ? 0 : 55))
      throw std::runtime_error("stacking stretch changed gap, packing or the reverse edge");
  };
  check(false, 50, 0);
  check(true, 50, 25);
  items[0].placement = parse_grid_placement("grid-column:1;max-height:25px").value();
  check(true, 25, 50);
  items[0].placement = parse_grid_placement("grid-column:1;height:10px").value();
  check(false, 10, 0);
  items[0].placement = parse_grid_placement("grid-column:1;align-self:normal").value();
  check(false, 10, 0);
}

void invalid() {
  GridLaneBox boxes[]{{{}, {10, 10}, {5, 5}}};
  if (layout_grid_lane_boxes({}, boxes, {})) throw std::runtime_error("invalid intrinsic range");
  boxes[0].max_content = {30, 30};
  boxes[0].placement.limits.width = GridItemLimit{std::numeric_limits<float>::infinity()};
  if (layout_grid_lane_boxes({}, boxes, {})) throw std::runtime_error("nonfinite preferred width");
  boxes[0].placement = parse_grid_placement("padding:5px").value();
  if (layout_grid_lane_boxes({}, boxes, {})) throw std::runtime_error("ignored decorations");
}

void max_content_minimum() {
  const auto grid = parse_grid_template("grid-template-columns:minmax(auto,15px)").value();
  GridLaneBox boxes[]{{parse_grid_placement("min-width:max-content").value(), {10, 2}, {50, 2}}};
  const auto result = layout_grid_lane_boxes(grid, boxes, {.available=20}).value();
  if (result.sizes.front().width != 50 || result.lanes.areas.front().grid_size != 50)
    throw std::runtime_error("explicit max-content minimum capped as auto");
  boxes[0].placement.limits.min_width = GridItemLimit{10};
  if (layout_grid_lane_boxes(grid, boxes, {.available=20}))
    throw std::runtime_error("ambiguous minimum constraints");
}
} // namespace

int main() {
  try {
    cyclic_percentages();
    intrinsic_sizes_and_margins();
    axes();
    stacking_stretch();
    invalid();
    max_content_minimum();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
