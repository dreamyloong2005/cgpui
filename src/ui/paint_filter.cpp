#include "cgpui/ui/paint.hpp"
#include "cgpui/renderer/image_filter.hpp"
#include "paint_offscreen_internal.hpp"

#include <utility>

namespace cgpui {

bool PaintList::draw_filter(Rect bounds, ImageAssetId id, const ImageFilter::Handle& filter,
                            ImageSamplingMode sampling) {
  if (!filter || !valid_offscreen_draw(bounds, id, sampling)) return false;

  // The argument may refer to an earlier command invalidated by append.
  auto retained = filter;
  draw_image(bounds, {.id = id, .logical_size = bounds.size,
      .pixel_width = retained->width, .pixel_height = retained->height}, {}, {}, sampling);
  commands_.back().image.filter = std::move(retained);
  return true;
}

} // namespace cgpui
