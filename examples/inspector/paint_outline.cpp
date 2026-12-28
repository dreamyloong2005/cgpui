#include "paint_outline.hpp"

#include "cgpui/devtools/preview.hpp"
#include "cgpui/renderer/planning/composition_transform.hpp"
#include "cgpui/ui/paint.hpp"

#include <cmath>

namespace inspector {
using namespace cgpui;
namespace {
bool valid(Rect box) {
  const auto [x, y] = box.origin;
  const auto [w, h] = box.size;
  return w > 0 && h > 0 && std::isfinite(x) && std::isfinite(y) &&
         std::isfinite(x + w) && std::isfinite(y + h);
}
} // namespace

void paint_outline(PaintList& list, const devtools::Preview& preview, const PaintSample& sample) {
  if (!valid(sample.local_bounds) || !valid(preview.image) || !valid({{}, preview.viewport}) ||
      (sample.clip && !valid(*sample.clip))) return;
  // PaintList has already transformed and intersected the clip in window space.
  const auto clip = preview.outline(sample.clip.value_or(Rect{{}, preview.viewport}));
  if (!clip || !valid(*clip)) return;

  const auto& [origin, size] = preview.image;
  const AffineTransform mapping{.scale_x = size.width / preview.viewport.width,
      .scale_y = size.height / preview.viewport.height, .translate_x = origin.x, .translate_y = origin.y};
  const auto transform = compose(mapping, sample.metadata.transform);
  const auto [x, y] = sample.local_bounds.origin;
  const auto [w, h] = sample.local_bounds.size;
  for (const float u : {x, x + w}) {
    for (const float v : {y, y + h}) {
      const auto point = transform_point({u, v}, transform);
      if (!std::isfinite(point.x) || !std::isfinite(point.y)) return;
    }
  }
  // Keep the local rectangle, not its axis-aligned hull. A faint fill remains
  // visible even if every edge lies outside the clip. Do not inherit opacity.
  list.push_clip(*clip);
  list.push_metadata({.transform = transform});
  list.fill_stroked_rounded_rect(sample.local_bounds, {1, .68F, .2F, .14F}, {},
                                {1, .75F, .3F, 1}, 1.5F);
  list.pop_metadata();
  list.pop_clip();
}
} // namespace inspector
