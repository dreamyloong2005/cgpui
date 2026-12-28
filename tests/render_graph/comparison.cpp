#include "cases.hpp"
#include "../support/linear_pixel_check.hpp"

#include <algorithm>
#include <array>
#include <iostream>

namespace lab::graph {
namespace {
using Pixel = std::array<std::uint8_t, 4>;
constexpr Pixel blue{0, 0, 255, 255}, green{0, 255, 0, 255};

// Analytic response of two [1,2,1]/4 filters to two step edges and an
// isolated green impulse. The sampled mesh exchanges red and blue.
Pixel filtered(unsigned x, unsigned y) {
  const std::uint8_t r = x < 6 ? 224 : x == 6 ? 168 : x == 7 ? 56 : 0;
  const std::uint8_t b = y < 18 ? 0 : y == 18 ? 40 : y == 19 ? 120 : 160;
  auto tap = [](unsigned position, unsigned center) {
    if (position == center) return 2;
    return position == center - 1 || position == center + 1 ? 1 : 0;
  };
  const auto g = static_cast<std::uint8_t>(12 * tap(x, 13) * tap(y, 10));
  return {b, g, r, 255};
}

Pixel sample(Tile tile, unsigned x, unsigned y, bool mixed) {
  if (tile == Tile::filtered) return filtered(x, y);
  if (tile == Tile::plain) return {191, 64, 128, 255};
  if (tile == Tile::tinted) return {128, 64, 191, 255};
  // Top edges in the unmirrored fixture. Each mesh writes UNORM8 before
  // the next one reads it; the two children reduce 128 to 64 and 32.
  constexpr unsigned top[]{0, 4, 8, 14, 18, 24, 28, 31};
  if (y < top[mixed ? 7 - x / 4 : x / 4]) return {0, 0, 0, 255};
  const std::uint8_t value = tile == Tile::first ? 128 : tile == Tile::second ? 64 : 32;
  return {0, value, 0, 255};
}
} // namespace

bool compare(const cgpui::RendererFramePixels& pixels, const Row& row, unsigned scale) {
  if (!pixels.valid() || (scale != 1 && scale != 2)) return false;
  const bool mixed = std::ranges::any_of(row, [](const Case& item) { return item.tile == Tile::plain; });
  cgpui_test::LinearPixelCheck check{pixels, "graph"};
  for (unsigned v = 0; v < 68 * scale; ++v) {
    for (unsigned u = 0; u < 144 * scale; ++u) {
      const unsigned x = u / scale, y = v / scale;
      auto expected = blue;
      if (y < 32 && x % 36 < 32) expected = sample(row[x / 36].tile, x % 36, y, mixed);
      if (x >= 2 && x < 30 && y >= 36) expected = sample(row[0].tile, x, y - 36, mixed);
      if (x >= 44 && x < 52 && y >= 44 && y < 52) expected = green;
      if (!check.match(u, v, expected, 2)) return false;
    }
  }
  std::cout << "graph.reference scale=" << scale << " pixels=" << check.count
            << " max_linear_byte_error=" << check.peak << '\n';
  return true;
}

} // namespace lab::graph
