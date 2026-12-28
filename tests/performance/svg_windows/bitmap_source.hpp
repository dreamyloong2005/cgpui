#pragma once

#include "source.hpp"

#include <cstdint>

namespace svg_windows {

// Private to the bitmap entry and the equivalence test, not the shared runner.
inline cgpui::ImageAsset make_bitmap(bool alternate) {
  cgpui::ImageAsset image{
      .id = {alternate ? 402U : 401U},
      .logical_size = {96, 64},
      .bitmap = {.width = 96, .height = 64, .stride = 384,
                 .format = cgpui::ImageFormat::rgba8_unorm}};
  auto& bitmap = image.bitmap;
  bitmap.pixels.resize(bitmap.stride * bitmap.height);
  for (std::uint32_t y = 0; y < bitmap.height; ++y) {
    for (std::uint32_t x = 0; x < bitmap.width; ++x) {
      auto* pixel = bitmap.pixels.data() + y * bitmap.stride + x * 4;
      const bool right = x >= bitmap.width / 2;
      pixel[0] = !alternate && !right ? 255 : 0;
      pixel[1] = alternate && right ? 255 : 0;
      pixel[2] = alternate != right ? 255 : 0;
      pixel[3] = 255;
    }
  }
  return image;
}

} // namespace svg_windows
