#include "paint_offscreen_internal.hpp"

#include <cmath>

namespace cgpui {

bool valid_offscreen_draw(Rect bounds, ImageAssetId id, ImageSamplingMode sampling) {
  return id.value && bounds.size.width > 0 && bounds.size.height > 0 &&
      std::isfinite(bounds.origin.x + bounds.size.width) &&
      std::isfinite(bounds.origin.y + bounds.size.height) &&
      (sampling == ImageSamplingMode::nearest || sampling == ImageSamplingMode::linear);
}

} // namespace cgpui
