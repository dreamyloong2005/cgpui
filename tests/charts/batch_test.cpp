#include "cgpui/raster/batch.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <limits>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using raster::Batch;
using Pixel = std::array<std::uint8_t, 4>;

Pixel at(const Batch& batch, unsigned x, unsigned y) {
  const auto& bitmap = batch.bitmap;
  const auto i = y * bitmap.stride + x * 4;
  return {bitmap.pixels.at(i), bitmap.pixels.at(i + 1),
          bitmap.pixels.at(i + 2), bitmap.pixels.at(i + 3)};
}

bool clear(const Batch& batch) {
  return std::ranges::all_of(batch.bitmap.pixels, [](auto byte) { return byte == 0; });
}

constexpr auto huge = std::numeric_limits<float>::max();
constexpr auto inf = std::numeric_limits<float>::infinity();
constexpr auto nan_value = std::numeric_limits<float>::quiet_NaN();
constexpr Color red{1, 0, 0}, blue{0, 0, 1};
constexpr Color translucent{1, 0, 0, 0.5F};
constexpr Pixel opaque{255, 0, 0, 255};
} // namespace

int main() {
  using namespace cgpui;
  Batch batch;
  const auto& bitmap = batch.bitmap;
  CHECK(batch.reset(8192, 1024));
  CHECK(bitmap.stride == 32768 && bitmap.pixels.size() == 32 * 1024 * 1024);
  CHECK(!batch.reset(1025, 8192) && bitmap.pixels.empty() && !bitmap.width && !bitmap.height);
  CHECK(!batch.reset(0, 1) && !batch.reset(1, 0));
  CHECK(!batch.reset(8193, 1) && !batch.reset(1, 8193));
  CHECK(!batch.reset(0xffff'ffffU, 0xffff'ffffU));
  batch.dot({}, 100, red);
  CHECK(batch.reset(17, 13) && bitmap.stride == 68 && bitmap.format == ImageFormat::rgba8_unorm);
  CHECK(clear(batch));
  batch.dot({nan_value, 1}, 3, red);
  batch.dot({8, 6}, inf, red);
  batch.line({1, -inf}, {5, 6}, 2, red);
  batch.line({0, 0}, {5, 6}, nan_value, red);
  batch.line({0, 0}, {5, 6}, -1, red);
  batch.triangle({0, 0}, {12, 6}, {2, nan_value}, red);
  batch.triangle({0, 0}, {12, 6}, {2, 8}, {1, inf, 0, 1});
  batch.triangle({0, 0}, {12, 6}, {2, 1}, red);
  batch.dot({-huge, huge}, 4, red);
  batch.line({huge, 10}, {huge, huge}, 3, red);
  batch.triangle({-huge, 4}, {-40, 8}, {-10, 12}, red);
  CHECK(clear(batch));

  batch.dot({6, 6}, 1, red);
  CHECK(at(batch, 6, 6) == Pixel{255, 0, 0, 191});
  CHECK(at(batch, 7, 6) == Pixel{});
  batch.dot({6, 6}, 3, blue);
  CHECK(at(batch, 6, 6) == Pixel{0, 0, 255, 255});
  batch.dot({0, 0}, 3, translucent);
  CHECK(at(batch, 0, 0) == Pixel{255, 0, 0, 128});
  batch.dot({0, 0}, 3, {0, 0, 1, 0.5F});
  CHECK(at(batch, 0, 0) == Pixel{85, 0, 170, 192});
  batch.dot({0, 0}, 3, {1, 1, 1, 0});
  CHECK(at(batch, 0, 0) == Pixel{85, 0, 170, 192});

  CHECK(batch.reset(17, 13) && clear(batch));
  batch.line({-huge, -huge}, {huge, huge}, 2, red);
  CHECK(at(batch, 0, 0) == opaque && at(batch, 12, 12) == opaque);
  CHECK(at(batch, 6, 7)[3] > 0 && at(batch, 6, 7)[3] < 255);
  CHECK(at(batch, 12, 1) == Pixel{});
  const auto diagonal = bitmap.pixels;
  CHECK(batch.reset(17, 13));
  batch.line({huge, huge}, {-huge, -huge}, 2, red);
  CHECK(bitmap.pixels == diagonal);
  batch.line({16.5F, huge}, {16.5F, -huge}, 1, red);
  CHECK(at(batch, 16, 0) == opaque && at(batch, 16, 12) == opaque);
  batch.line({2, 10}, {2, 10}, 2, red);
  CHECK(at(batch, 2, 10) == Pixel{255, 0, 0, 191});

  // Shared diagonal crosses tile boundaries. Neither winding nor draw
  // order may leave a translucent crack or double-darken the join.
  for (int order = 0; order < 2; ++order) {
    CHECK(batch.reset(17, 13));
    const Point a{0, 0}, b{17, 0}, c{17, 13}, d{0, 13};
    if (!order) batch.triangle(a, b, c, translucent);
    batch.triangle(d, c, a, translucent);
    if (order) batch.triangle(c, b, a, translucent);
    for (unsigned y = 0; y < bitmap.height; ++y)
      for (unsigned x = 0; x < bitmap.width; ++x)
        CHECK(at(batch, x, y) == Pixel{255, 0, 0, 128});
  }
  CHECK(batch.reset(13, 9));
  batch.triangle({-huge, -huge}, {huge, -huge}, {huge, huge}, red);
  CHECK(at(batch, 12, 8) == opaque && at(batch, 0, 8) == Pixel{});
  CHECK(at(batch, 5, 5) == Pixel{255, 0, 0, 128});

  CHECK(batch.reset(257, 7));
  for (unsigned i = 0; i < 1'000'000; ++i) {
    const auto x = static_cast<float>(i) / 3906;
    batch.line({x, 3.5F}, {static_cast<float>(i + 1) / 3906, 3.5F}, 2, red);
  }
  for (unsigned i = 0; i < 256; ++i) CHECK(at(batch, i, 3) == opaque);
  CHECK(at(batch, 120, 2) == Pixel{255, 0, 0, 128});
  ImageAsset asset{.id = {1}, .bitmap = std::move(batch.bitmap)};
  CHECK(batch.reset(257, 7) && clear(batch) && asset.bitmap.pixels.size() == 257 * 7 * 4);
  return 0;
}
