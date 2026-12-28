#pragma once

#include "cgpui/charts/chart.hpp"
#include "cgpui/ui/paint.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return false; } } while (false)

namespace charts_compact_test {
using namespace cgpui;
using Bitmap = DecodedImageBitmap;

inline int pixel(double value) {
  const auto n = std::round(value);
  return n >= 0 && n <= 8192 && std::abs(n - value) < 0.001 ? static_cast<int>(n) : -1;
}

inline bool tight(const Bitmap& b) {
  return b.width && b.height && b.width <= 8192 && b.height <= 8192 && b.format == ImageFormat::rgba8_unorm &&
         b.stride == b.width * 4 && b.pixels.size() == b.stride * b.height;
}

inline const std::uint8_t* texel(const Bitmap& b, int x, int y) {
  return b.pixels.data() + std::clamp(y, 0, int(b.height) - 1) * b.stride +
         std::clamp(x, 0, int(b.width) - 1) * 4;
}

// Recover the physical plot without knowing how the atlas was packed.
// A one-texel ring must contain the *neighbouring* image data, not
// copies of the edge inside each piece (except at the outer plot).
inline bool restore(const PaintList& list, Rect plot, const ImageAsset& asset, const Bitmap& full,
             bool packed, std::size_t& draws) {
  const auto& atlas = asset.bitmap;
  const int width = full.width, height = full.height;
  CHECK(tight(full) && tight(atlas));
  if (packed) CHECK(4 * atlas.pixels.size() <= 3 * full.pixels.size());
  else CHECK(atlas.width == full.width && atlas.height == full.height && atlas.pixels == full.pixels);
  std::vector<std::uint8_t> output(full.pixels.size()), covered(width * height);
  draws = 0;
  for (const auto& command : list.commands()) {
    if (command.kind != PaintCommandKind::image) continue;
    const auto& image = command.image;
    const auto& desc = image.asset;
    CHECK(++draws <= 24 && desc.id == asset.id && desc.format == atlas.format);
    CHECK(desc.pixel_width == atlas.width && desc.pixel_height == atlas.height);
    CHECK(desc.stride == atlas.stride && desc.byte_size == atlas.pixels.size());
    CHECK(!image.tint && !image.scene && image.sampling == ImageSamplingMode::linear);
    CHECK(image.source_rect.has_value() == packed);
    const auto src = image.source_rect.value_or(Rect{{}, {float(width), float(height)}});
    const int u = pixel(src.origin.x), v = pixel(src.origin.y);
    const int w = pixel(src.size.width), h = pixel(src.size.height);
    CHECK(u >= 0 && v >= 0 && w > 0 && h > 0 && u + w <= int(atlas.width) && v + h <= int(atlas.height));
    const auto dst = image.bounds;
    const double sx = width / double(plot.size.width), sy = height / double(plot.size.height);
    const int x = pixel((dst.origin.x - plot.origin.x) * sx), y = pixel((dst.origin.y - plot.origin.y) * sy);
    CHECK(x >= 0 && y >= 0 && x + w <= width && y + h <= height);
    CHECK(pixel(dst.size.width * sx) == w && pixel(dst.size.height * sy) == h);
    const auto halo = [&](int i, int j) {
      return !std::memcmp(texel(atlas, u + i, v + j), texel(full, x + i, y + j), 4);
    };
    for (int i = -1; i <= w; ++i) CHECK(halo(i, -1) && halo(i, h));
    for (int j = 0; j < h; ++j) {
      CHECK(halo(-1, j) && halo(w, j));
      const auto start = (y + j) * width + x;
      for (int i = 0; i < w; ++i) CHECK(!covered[start + i]++);
      std::memcpy(output.data() + 4 * start, texel(atlas, u, v + j), 4 * w);
    }
  }
  CHECK(draws && (packed || draws == 1) && output == full.pixels);
  // A skipped transparent pixel must not cut off a neighbouring texel's
  // bilinear footprint, including across a corner or between strips.
  for (int i = 0; i < width * height; ++i) {
    if (!output[4 * i + 3]) continue;
    const int x = i % width, y = i / width;
    for (int j = std::max(y - 1, 0); j <= std::min(y + 1, height - 1); ++j)
      for (int k = std::max(x - 1, 0); k <= std::min(x + 1, width - 1); ++k)
        CHECK(covered[j * width + k]);
  }
  return true;
}

} // namespace charts_compact_test
