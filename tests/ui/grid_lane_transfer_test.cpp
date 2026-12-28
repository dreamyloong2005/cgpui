#include "cgpui/ui/grid_css.hpp"
#include "cgpui/ui/grid_lane_item.hpp"

#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace cgpui;

void capped(bool columns) {
  const auto grid = parse_grid_template(columns ? "grid-template-columns:minmax(auto,0px)" :
                                                  "grid-template-rows:minmax(auto,0px)").value();
  const GridLaneOptions options{.columns=columns, .intrinsic=true};
  GridLaneBox boxes[]{{{}, {104, 56}, {104, 56}, Size{4, 6}}};
  auto result = layout_grid_lane_boxes(grid, boxes, options).value();
  if (result.lanes.grid_size != (columns ? 4 : 6) || result.sizes[0].width != 104 ||
      result.sizes[0].height != 56)
    throw std::runtime_error("normal image lost natural size or noncompressible edge");
  boxes[0].placement = parse_grid_placement("place-self:stretch").value();
  result = layout_grid_lane_boxes(grid, boxes, options).value();
  if (result.sizes[0].width != 4 || result.sizes[0].height != 6)
    throw std::runtime_error("stretched zero content lost decorations");
  const auto uncapped = parse_grid_template(columns ? "grid-template-columns:auto" :
                                                      "grid-template-rows:auto").value();
  result = layout_grid_lane_boxes(uncapped, boxes, {.columns=columns, .available=1}).value();
  if (result.lanes.grid_size != 1 || result.lanes.areas[0].grid_size != (columns ? 104 : 56))
    throw std::runtime_error("edge floor incorrectly replaced the automatic minimum");
}

void feedback() {
  const auto grid = parse_grid_template("grid-template-columns:54px 104px;row-gap:3px").value();
  const GridLaneBox image{parse_grid_placement("justify-self:stretch").value(),
                          {104, 56}, {104, 56}, Size{4, 6}};
  const GridLaneBox boxes[]{image, image, image};
  const auto r = layout_grid_lane_boxes(grid, boxes, {.available=158}).value();
  if (r.sizes[0].height != 31 || r.sizes[1].height != 56 || r.lanes.areas[2].track != 0 ||
      r.lanes.areas[2].stacking_offset != 34 || r.lanes.stacking_size != 65)
    throw std::runtime_error("image transfer did not feed subsequent lane packing");
  const auto vertical = parse_grid_template(
      "writing-mode:vertical-rl;grid-template-columns:31px").value();
  const auto item = layout_grid_lane_boxes(vertical, {&image, 1}, {.available=31}).value();
  if (item.sizes[0].width != 54 || item.sizes[0].height != 31)
    throw std::runtime_error("vertical image transferred on wrong physical axis");
}

void mixed() {
  const auto grid = parse_grid_template("grid-template-columns:minmax(auto,0)").value();
  GridLaneBox boxes[]{{{}, {75, 50}, {75, 50}, Size{}},
                      {parse_grid_placement("aspect-ratio:1").value()}};
  auto r = layout_grid_lane_boxes(grid, boxes, {.available=200}).value();
  if (r.lanes.grid_size != 200 || r.sizes[0].width != 75 || r.sizes[1].width || r.sizes[1].height)
    throw std::runtime_error("automatic image was confused with an empty ratio item");
  boxes[0].replaced_edges = Size{75, 0};
  if (layout_grid_lane_boxes(grid, boxes, {})) throw std::runtime_error("invalid natural content");
  boxes[0].replaced_edges = Size{0, std::numeric_limits<float>::quiet_NaN()};
  if (layout_grid_lane_boxes(grid, boxes, {})) throw std::runtime_error("nonfinite decoration");
}
} // namespace

int main() {
  try {
    capped(true);
    capped(false);
    feedback();
    mixed();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
