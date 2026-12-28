#include "cgpui/ui/paint.hpp"
#include "cgpui/renderer/native_pass.hpp"
#include "paint_offscreen_internal.hpp"

#include <utility>

namespace cgpui {

bool PaintList::draw_native(Rect bounds, ImageAssetId id, NativePass::Handle pass,
                            ImageSamplingMode sampling) {
  if (!pass || pass.use_count() == 0 || !valid_offscreen_draw(bounds, id, sampling)) return false;
  draw_image(bounds, {.id = id, .logical_size = bounds.size,
      .pixel_width = pass->width, .pixel_height = pass->height}, {}, {}, sampling);
  commands_.back().image.native_pass = std::move(pass);
  return true;
}

} // namespace cgpui
