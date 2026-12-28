#include "cgpui/raster/batch.hpp"

#include <algorithm>
#include <iostream>

int main() {
  using namespace cgpui;
  raster::Batch surface;
  if (!surface.reset(17, 13)) return 1;
  const auto& bitmap = surface.bitmap;
  if (bitmap.format != ImageFormat::rgba8_unorm || bitmap.width != 17 ||
      bitmap.height != 13 || bitmap.stride != 68) return 2;

  // A shared diagonal must not leave cracks or blend the same sample twice.
  constexpr Color red{1, 0, 0, 0.5F};
  surface.triangle({0, 0}, {17, 0}, {17, 13}, red);
  surface.triangle({0, 13}, {17, 13}, {0, 0}, red);
  for (unsigned y = 0; y < bitmap.height; ++y) {
    for (unsigned x = 0; x < bitmap.width; ++x) {
      const auto i = y * bitmap.stride + x * 4;
      if (bitmap.pixels.at(i) != 255 || bitmap.pixels.at(i + 1) ||
          bitmap.pixels.at(i + 2) || bitmap.pixels.at(i + 3) != 128) return 3;
    }
  }
  if (!surface.reset(17, 13) || bitmap.pixels.size() != 17 * 13 * 4 ||
      !std::ranges::all_of(bitmap.pixels, [](auto byte) { return byte == 0; })) return 4;
  surface.line({0, 6.5F}, {17, 6.5F}, 2, {0, 0, 1});
  surface.dot({8, 6}, 3, {1, 0, 0});
  if (bitmap.pixels.at(6 * bitmap.stride + 2) != 255 ||
      bitmap.pixels.at(6 * bitmap.stride + 8 * 4) != 255) return 5;
  std::cout << "sdk_raster_consumer: edge coverage and surface reuse verified\n";
  return 0;
}
