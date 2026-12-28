#include "element_grid_ratio_internal.hpp"

#include "cgpui/ui/element_image_nodes.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {

Size image_ratio(const ImageElement& image, std::optional<GridAspectRatio> ratio) {
  const auto& natural = image.source().intrinsic_size();
  if (!natural) return image_dimensions(image.asset(), ratio);
  if (ratio && ratio->width > 0 && ratio->height > 0 && (!ratio->prefer_natural || !natural->ratio))
    return {ratio->width, ratio->height};
  return natural->ratio.value_or(Size{});
}

// A specified or stretched dimension transfers through the natural aspect
// ratio to the other auto dimension, before padding and margins are added.
void constrain_image(LayoutConstraints& limits, Size ratio, const Style& s,
                     std::optional<float> width, std::optional<float> height,
                     std::optional<Size> natural) {
  const auto [w, h] = ratio;
  const auto& m = s.margin;
  const auto& p = s.padding;
  const float x = m.left + p.left + m.right + p.right;
  const float y = m.top + p.top + m.bottom + p.bottom;
  if (!width && limits.min_size.width == limits.max_size.width && std::isfinite(limits.min_size.width))
    width = positive(limits.min_size.width - x);
  if (!height && limits.min_size.height == limits.max_size.height && std::isfinite(limits.min_size.height))
    height = positive(limits.min_size.height - y);
  if (natural && !(w > 0 && h > 0)) {
    // A raster backing store or the CSS default object size must not
    // invent a ratio. Each missing axis takes its own natural fallback.
    if (!width) width = natural->width;
    if (!height) height = natural->height;
  }
  if (w > 0 && h > 0 && (!width || !height)) {
    // CSS Sizing §4.4: clamp the definite axis before transferring it.
    // Only the auto dimension may break the ratio to satisfy its limits.
    const auto clamped = [](float preferred, float min, float max, float edges) {
      return positive(std::max(min - edges, std::min(max - edges, preferred)));
    };
    double dw = w, dh = h;
    if (width) {
      height = static_cast<float>(clamped(*width, s.min_size.width, s.max_size.width, x) * dh / dw);
    } else if (height) {
      width = static_cast<float>(clamped(*height, s.min_size.height, s.max_size.height, y) * dw / dh);
    } else {
      // Resolve auto/auto at the image's intrinsic scale, not at the
      // viewBox scale. Zero intrinsic width still owns the inline axis.
      if (natural) {
        dw = natural->width;
        dh = dw ? dw * h / w : natural->height;
      }
      if (!dw || !dh) {
        width = static_cast<float>(dw);
        height = static_cast<float>(dh);
      } else {
        const double max = std::min((s.max_size.width - x) / dw, (s.max_size.height - y) / dh);
        const double min = std::max((s.min_size.width - x) / dw, (s.min_size.height - y) / dh);
        const double factor = std::max({0.0, min, std::min(max, 1.0)});
        width = static_cast<float>(dw * factor);
        height = static_cast<float>(dh * factor);
      }
    }
  }
  const auto fix = [](float& lo, float& hi, float value, float min, float max) {
    lo = hi = std::clamp(value, min, std::max(min, max));
  };
  if (width) fix(limits.min_size.width, limits.max_size.width, *width + x,
                 s.min_size.width, s.max_size.width);
  if (height) fix(limits.min_size.height, limits.max_size.height, *height + y,
                  s.min_size.height, s.max_size.height);
}

} // namespace cgpui::grid_detail
