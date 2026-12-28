#include "bitmap_source.hpp"
#include "vector_source.hpp"

#include <array>
#include <cstdint>
#include <iostream>

namespace {

bool matches(const cgpui::ImageAsset& image, bool alternate) {
  const auto& bitmap = image.bitmap;
  if (image.id.value != (alternate ? 402U : 401U) || image.logical_size.width != 96 ||
      image.logical_size.height != 64 || bitmap.width != 96 || bitmap.height != 64 ||
      bitmap.stride != 384 || bitmap.pixels.size() != 64 * 384 ||
      bitmap.format != cgpui::ImageFormat::rgba8_unorm) return false;
  using Pixel = std::array<std::uint8_t, 4>;
  constexpr Pixel red{255, 0, 0, 255}, green{0, 255, 0, 255}, blue{0, 0, 255, 255};
  const Pixel left = alternate ? blue : red;
  const Pixel right = alternate ? green : blue;
  for (std::uint32_t y = 0; y < 64; ++y) {
    for (std::uint32_t x = 0; x < 96; ++x) {
      const auto* p = bitmap.pixels.data() + y * 384 + x * 4;
      if (Pixel{p[0], p[1], p[2], p[3]} != (x < 48 ? left : right)) return false;
    }
  }
  return true;
}

} // namespace

int main() {
  for (const bool alternate : {false, true, false}) {
    const auto bitmap = svg_windows::make_bitmap(alternate);
    const auto vector = svg_windows::make_vector(alternate);
    if (!matches(bitmap, alternate) || !matches(vector, alternate) ||
        bitmap.bitmap.pixels != vector.bitmap.pixels) {
      std::cerr << "Window probe image mismatch: alternate=" << alternate << '\n';
      return 1;
    }
  }
  return 0;
}
