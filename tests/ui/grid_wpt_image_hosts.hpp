#pragma once

#include "grid_wpt_vector_image.hpp"
#include "grid_wpt_image_margin.hpp"
#include "grid_wpt_image_alpha.hpp"
#include "grid_wpt_lane_bitmap.hpp"

namespace grid_wpt {
inline std::optional<std::string> image_host(const Request& r, const std::string& source) {
  if (r.property == "vector-image") return vector_image(r, source);
  if (r.property == "lane-bitmap" || r.property == "bitmap-reference") return lane_bitmap(r, source);
  if (r.property == "image-alpha") return image_alpha(r, source);
  if (r.property == "image-margin" || r.property == "image-margin-ref") return image_margin(r, source);
  return {};
}
} // namespace grid_wpt
