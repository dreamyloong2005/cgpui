#pragma once

#include "cgpui/ui/grid_lane_containment.hpp"
#include "grid_wpt_bitmap.hpp"

namespace grid_wpt {

inline std::string lane_bitmap(const Request& r, const std::string& css) {
  using namespace cgpui;
  const auto asset = bitmap_asset(r);
  const auto& b = r.boxes.front();
  Style style;
  LayoutInput input;
  if (r.property == "lane-bitmap") {
    const auto tracks = checked(parse_grid_template(css, r.context));
    if (!tracks.lanes || tracks.lanes->display != GridLaneDisplay::block ||
        !b.values.contains("inner_width") || !b.values.contains("inner_height") ||
        b.values.contains("width") || b.values.contains("height"))
      throw std::runtime_error("missing image size containment");
    const auto lane = checked(layout_size_contained_grid_lanes(tracks, {}, {.intrinsic=true},
        {.width=b.get("inner_width"), .height=b.get("inner_height"), .empty_control=asset.logical_size}));
    input.constraints.min_size = input.constraints.max_size = {lane.grid_size, lane.stacking_extent};
  } else {
    if (r.property != "bitmap-reference" || !css.empty() || b.values.contains("inner_width") ||
        b.values.contains("inner_height") || !(b.get("width") > 0 && b.get("height") > 0))
      throw std::runtime_error("expected an explicitly sized image reference");
    style.preferred_size = {b.get("width"), b.get("height")};
  }
  ImageElement image(ImageElementKind::image, image_source(asset), {.base=style});
  (void)image.layout(input);
  PaintList list;
  image.paint(list);
  return bitmap_command(b, asset, list);
}

} // namespace grid_wpt
