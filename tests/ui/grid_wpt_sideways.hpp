#pragma once

#include "cgpui/renderer/renderer_types.hpp"

#include <stdexcept>
#include <string>

namespace grid_wpt {

// CSS Writing Modes §5: Latin in mixed vertical text is rotated 90°
// clockwise. Only this exact unit transform is accepted by the paint host.
inline constexpr cgpui::PaintMetadata sideways_text{.transform = {0, 1, -1, 0}};

// At unit scale this maps every device pixel onto exactly one other
// device pixel. Rotate the atlas upload as well as its destination quad.
inline void rotate_mask(cgpui::Rect& bounds, std::string& alpha) {
  const auto [x, y] = bounds.origin;
  const auto [w, h] = bounds.size;
  if (!(w > 0 && h > 0 && w <= 256 && h <= 256))
    throw std::runtime_error("invalid vertical glyph dimensions");
  const int width = static_cast<int>(w), height = static_cast<int>(h);
  if (width != w || height != h || alpha.size() != static_cast<std::size_t>(width * height))
    throw std::runtime_error("invalid vertical glyph mask");
  const auto source = alpha;
  for (int row = 0; row < height; ++row)
    for (int column = 0; column < width; ++column)
      alpha[column * height + (height - 1 - row)] = source[row * width + column];
  bounds = {{-y - h, x}, {h, w}};
}

} // namespace grid_wpt
