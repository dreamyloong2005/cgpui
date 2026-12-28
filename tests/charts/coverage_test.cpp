#include "cgpui/raster/batch.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using Pixel = std::array<std::uint8_t, 4>;

// Reference lanes, left to right: (1,3), (3,7), (5,1), (7,5) in eighths.
// Supply the four *individual* colors after compositing, not a coverage
// fraction of the previous resolved pixel. No rasterizer or blend code here.
bool matches(const raster::Batch& batch, std::array<Pixel, 4> lanes) {
  double weight = 0;
  std::array<double, 3> sum{};
  for (auto p : lanes) {
    weight += p[3];
    for (int c = 0; c < 3; ++c) sum[c] += p[c] * p[3];
  }
  Pixel expected{};
  expected[3] = static_cast<std::uint8_t>(std::lround(weight / 4));
  if (expected[3])
    for (int c = 0; c < 3; ++c) expected[c] = static_cast<std::uint8_t>(std::lround(sum[c] / weight));
  return std::ranges::equal(batch.bitmap.pixels, expected);
}

constexpr Pixel clear{};
constexpr Color red{1, 0, 0, 0.5F}, blue{0, 0, 1, 0.5F};
constexpr Pixel r{255, 0, 0, 128}, b{0, 0, 255, 128};
constexpr Pixel purple{85, 0, 170, 192}; // 128/255 blue over 128/255 red

void top(raster::Batch& batch, Color color) {
  batch.line({-1, 0.25F}, {2, 0.25F}, 0.5F, color);
}

void left(raster::Batch& batch, Color color) {
  batch.triangle({-2, -2}, {0.75F, -2}, {0.75F, 4}, color);
}
} // namespace

int main() {
  // One, two and three lanes over empty pixels. No sample lies on an edge.
  for (int alpha = 0; alpha <= 255; ++alpha) {
    raster::Batch batch;
    const Color ink{17 / 255.F, 139 / 255.F, 223 / 255.F, alpha / 255.F};
    const Pixel p{17, 139, 223, static_cast<std::uint8_t>(alpha)};
    CHECK(batch.reset(1, 1));
    batch.dot({0.125F, 0.375F}, 0.125F, ink);
    CHECK(matches(batch, {p, clear, clear, clear}));
    CHECK(batch.reset(1, 1));
    top(batch, ink);
    CHECK(matches(batch, {p, clear, p, clear}));
    CHECK(batch.reset(1, 1));
    left(batch, ink);
    CHECK(matches(batch, {p, p, p, clear}));
  }

  raster::Batch batch;
  CHECK(batch.reset(1, 1));
  // A resolved alpha of zero does not imply all four samples are empty.
  constexpr Pixel faint_red{255, 0, 0, 1}, faint_blue{0, 0, 255, 1};
  batch.dot({0.125F, 0.375F}, 0.125F, {1, 0, 0, 1 / 255.F});
  CHECK(matches(batch, {faint_red, clear, clear, clear}));
  batch.dot({0.375F, 0.875F}, 0.125F, {0, 0, 1, 1 / 255.F});
  CHECK(matches(batch, {faint_red, faint_blue, clear, clear}));

  CHECK(batch.reset(1, 1));
  top(batch, red);
  top(batch, blue);
  CHECK(matches(batch, {purple, clear, purple, clear}));
  batch.dot({0.5F, 0.5F}, 1, blue);
  constexpr Pixel twice{36, 0, 219, 224};
  CHECK(matches(batch, {twice, b, twice, b}));

  CHECK(batch.reset(1, 1));
  left(batch, red);
  batch.line({-1, 0.75F}, {2, 0.75F}, 0.5F, blue);
  CHECK(matches(batch, {r, purple, r, b}));
  batch.dot({0.5F, 0.5F}, 1, {0, 1, 0, 1});
  constexpr Pixel green{0, 255, 0, 255}, orange{128, 127, 0, 255};
  CHECK(matches(batch, {green, green, green, green}));
  top(batch, red);
  CHECK(matches(batch, {orange, green, orange, green}));

  // Repeated solid ink must take the union, not add resolved alphas.
  // Changing ink transfers the exact lanes, not copies of the mean.
  constexpr Color solid{0, 1, 0, 1};
  constexpr Pixel teal{0, 127, 128, 255};
  CHECK(batch.reset(1, 1));
  top(batch, solid);
  top(batch, solid);
  CHECK(matches(batch, {green, clear, green, clear}));
  left(batch, solid);
  CHECK(matches(batch, {green, green, green, clear}));
  batch.dot({0.5F, 0.5F}, 1, blue);
  CHECK(matches(batch, {teal, teal, teal, b}));
  batch.dot({0.5F, 0.5F}, 1, solid);
  CHECK(matches(batch, {green, green, green, green}));
  top(batch, red);
  CHECK(matches(batch, {orange, green, orange, green}));

  CHECK(batch.reset(1, 1));
  top(batch, solid);
  batch.line({-1, 0.75F}, {2, 0.75F}, 0.5F, solid);
  CHECK(matches(batch, {green, green, green, green}));
  left(batch, blue);
  CHECK(matches(batch, {teal, teal, teal, green}));

  // Distinct hues make an accidental alias between pages observable.
  for (unsigned pass = 0; pass < 2; ++pass) {
    CHECK(batch.reset(16, 8));
    const auto dot = [&](unsigned i, float u, float v) {
      batch.dot({i % 16 + u, i / 16 + v}, 0.125F, {(i + 1) / 255.F, 0, 0, 0.5F});
    };
    for (unsigned i = 0; i < 128; ++i) dot(i, 0.125F, 0.375F);
    for (unsigned i = 128; i-- > 0;) dot(i, 0.375F, 0.875F);
    for (unsigned i = 0; i < 128; ++i) {
      const auto* p = batch.bitmap.pixels.data() + 4 * i;
      CHECK(p[0] == i + 1 && p[1] == 0 && p[2] == 0 && p[3] == 64);
    }
  }

  // Fill every slot across page boundaries and a partial final region.
  // Opaque replacement must refresh each stored lane without leaking a
  // slot; the next translucent stroke should see only the new background.
  CHECK(batch.reset(33, 17));
  for (unsigned pass = 0; pass < 4; ++pass) {
    for (unsigned y = 0; y < 17; ++y) {
      batch.line({-1, y + 0.25F}, {34, y + 0.25F}, 0.5F, red);
      batch.line({-1, y + 0.5F}, {34, y + 0.5F}, 1, solid);
      batch.line({-1, y + 0.75F}, {34, y + 0.75F}, 0.5F, blue);
    }
    for (std::size_t i = 0; i < batch.bitmap.pixels.size(); i += 4) {
      const auto* p = batch.bitmap.pixels.data() + i;
      CHECK(p[0] == 0 && p[1] == 191 && p[2] == 64 && p[3] == 255);
    }
  }
  return 0;
}
