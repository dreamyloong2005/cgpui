#include "cgpui/ui/paint.hpp"
#include "cgpui/renderer/compute_pass.hpp"
#include "paint_offscreen_internal.hpp"

#include <utility>

namespace cgpui {

bool PaintList::draw_compute(Rect bounds, ImageAssetId id, ComputePass::Handle compute,
                             ImageSamplingMode sampling) {
  if (!compute || !valid_offscreen_draw(bounds, id, sampling)) return false;
  draw_image(bounds, {.id = id, .logical_size = bounds.size,
      .pixel_width = compute->width, .pixel_height = compute->height}, {}, {}, sampling);
  commands_.back().image.compute = std::move(compute);
  return true;
}

} // namespace cgpui
