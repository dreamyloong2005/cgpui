#include "cgpui/ui/grid_css.hpp"
#include "cgpui/ui/grid_lane_image.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

void natural_and_explicit_ratio() {
  const auto grid = parse_grid_template("grid-template-columns:repeat(auto-fill,auto);gap:10px",
                                        {.profile=GridCssProfile::lanes}).value();
  const ImageAssetDescriptor asset{.logical_size = {60, 30}};
  const GridLaneImage square{parse_grid_placement("width:100%;aspect-ratio:1").value(), asset};
  const GridLaneImage wide{parse_grid_placement("width:100%;aspect-ratio:auto 1").value(), asset};
  const GridLaneImage images[]{square, wide, wide};
  const auto result = layout_grid_lane_images(grid, images, {.available=160}).value();
  if (result.lanes.tracks.resolved_css() != "75px 75px" ||
      result.sizes[0].width != 75 || result.sizes[0].height != 75 ||
      result.sizes[1].width != 75 || result.sizes[1].height != 37.5F ||
      result.lanes.areas[2].track != 1 || result.lanes.areas[2].stacking_offset != 47.5F)
    throw std::runtime_error("image dimensions or final stacking offset");
}

void unequal_tracks() {
  const auto grid = parse_grid_template("grid-template-rows:100px 40px").value();
  const GridLaneImage image{parse_grid_placement("height:50%;aspect-ratio:2").value(),
                            {.logical_size = {30, 60}}};
  GridLaneImage images[]{image, image, image, image};
  const GridLaneOptions options{.columns=false, .available=140};
  const auto result = layout_grid_lane_images(grid, images, options).value();
  if (result.sizes[0].width != 100 || result.sizes[0].height != 50 ||
      result.sizes[2].width != 40 || result.sizes[2].height != 20 ||
      result.lanes.areas[3].track != 1 || result.lanes.areas[3].stacking_offset != 80)
    throw std::runtime_error("stale percentage image size in unequal row lanes");
  images[0].placement = parse_grid_placement("height:50%;width:20px").value();
  if (layout_grid_lane_images(grid, images, options))
    throw std::runtime_error("ignored fixed image stacking size");
  images[0] = image;
  images[0].asset = {};
  if (layout_grid_lane_images(grid, images, options))
    throw std::runtime_error("ignored missing natural dimensions");
}

void capped_stretch() {
  const auto grid = parse_grid_template("grid-template-columns:repeat(auto-fill,auto);gap:10px",
                                        {.profile=GridCssProfile::lanes}).value();
  GridLaneImage image{parse_grid_placement("width:stretch;max-width:100px").value(),
                      {.logical_size={180, 90}}};
  GridLaneImage images[]{image, image, image, image, image, image};
  const auto result = layout_grid_lane_images(grid, images, {.available=400}).value();
  if (result.lanes.tracks.sizes.size() != 3 || result.sizes[0].width != 100 ||
      result.sizes[0].height != 50 || result.lanes.areas[3].stacking_offset != 60)
    throw std::runtime_error("stretch cap did not affect auto-repeat count and stacking");
  images[0].placement = parse_grid_placement("width:stretch;max-width:50%").value();
  if (layout_grid_lane_images(grid, images, {.available=400}))
    throw std::runtime_error("unexpected cyclic stretch cap");
}

void stacking_percentage() {
  const auto grid = parse_grid_template("grid-template-columns:auto;inline-size:min-content",
                                        {.profile=GridCssProfile::lanes}).value();
  GridLaneImage image{parse_grid_placement("height:50%;max-height:75px").value(),
                      {.logical_size={60, 30}}};
  GridLaneImage images[]{image, image};
  GridLaneOptions options{.intrinsic=true};
  if (layout_grid_lane_images(grid, images, options))
    throw std::runtime_error("accepted indefinite stacking percentage");
  for (float height : {200.F, 100.F, 0.F, 240.F}) {
    options.stacking_extent = height;
    const auto result = layout_grid_lane_images(grid, images, options).value();
    const float h = height > 150 ? 75 : height / 2;
    if (result.lanes.grid_size != h*2 || result.sizes[0].height != h ||
        result.sizes[1].width != h*2 || result.lanes.areas[1].stacking_offset != h)
      throw std::runtime_error("stale stacking percentage in intrinsic lane width");
  }
  const auto rows = parse_grid_template("grid-template-rows:auto").value();
  images[0].placement = parse_grid_placement("width:25%").value();
  images[1].placement = parse_grid_placement("height:100%").value();
  options.columns = false;
  const auto mixed = layout_grid_lane_images(rows, images, options).value();
  if (mixed.lanes.grid_size != 30 || mixed.sizes[0].height != 30 || mixed.sizes[1].width != 60 ||
      mixed.lanes.areas[1].stacking_offset != 60)
    throw std::runtime_error("mixed percentage axes in one row lane");
}

} // namespace

int main() {
  try {
    natural_and_explicit_ratio();
    unequal_tracks();
    capped_stretch();
    stacking_percentage();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
