#include "cgpui/raster/batch.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <utility>

namespace {
using namespace cgpui;
using Pixel = std::array<std::uint8_t, 4>;
using Lanes = std::array<Pixel, 4>;
constexpr unsigned width = 35, height = 27;
constexpr Point samples[]{{0.125F, 0.375F}, {0.375F, 0.875F}, {0.625F, 0.125F}, {0.875F, 0.625F}};

struct Stroke {
  Point a, b;
  float diameter;
  Pixel ink;
};

// Test every subsample on the surface against the original capsule. No
// major-axis walk, slope, bounding box or endpoint clipping in this oracle.
bool inside(Stroke s, double x, double y) {
  const double dx = s.b.x - s.a.x, dy = s.b.y - s.a.y;
  const double px = x - s.a.x, py = y - s.a.y;
  const double along = px * dx + py * dy;
  const double length2 = dx * dx + dy * dy;
  const double radius = s.diameter / 2.0;
  if (along <= 0) return px * px + py * py <= radius * radius;
  if (along >= length2) {
    const double qx = x - s.b.x, qy = y - s.b.y;
    return qx * qx + qy * qy <= radius * radius;
  }
  const double cross = px * dy - py * dx;
  return cross * cross <= radius * radius * length2;
}

std::uint8_t byte(double value) { return static_cast<std::uint8_t>(std::lround(value)); }

// Each covered lane is quantized between strokes. Resolve only when reading
// the pixel, retaining the individual lanes even if their mean rounds to zero.
void blend(Pixel& dst, Pixel src) {
  const double front = src[3] * 255, back = dst[3] * (255 - src[3]);
  if (!front) return;
  for (unsigned c = 0; c < 3; ++c)
    dst[c] = byte((front * src[c] + back * dst[c]) / (front + back));
  dst[3] = byte((front + back) / 255);
}

Pixel resolve(const Lanes& lanes) {
  double total = 0;
  std::array<double, 3> sums{};
  for (auto color : lanes) {
    total += color[3];
    for (unsigned c = 0; c < 3; ++c) sums[c] += color[c] * color[3];
  }
  Pixel result{};
  result[3] = byte(total / 4);
  if (result[3])
    for (unsigned c = 0; c < 3; ++c) result[c] = byte(sums[c] / total);
  return result;
}

constexpr Pixel navy{27, 119, 232, 255}, gold{245, 176, 4, 117}, rose{196, 45, 83, 160};
constexpr Stroke strokes[]{
    {{-4, 8}, {42, 8}, 0.25F, {90, 187, 161, 1}}, // samples exactly on the boundary
    {{7.5F, 8.5F}, {32.5F, 8.5F}, 1.7F, rose},
    {{8, -4}, {8, 32}, 1.25F, gold},
    {{4, 14}, {31, 15}, 1.7F, navy},
    {{12, 3}, {11, 25}, 1.7F * 1.5F, rose},
    {{3, 5}, {24, 26}, 2.5F, gold},
    {{9, 25}, {29, 5}, 3, navy},
    {{-7, 17}, {43, -2}, 4, rose},
    {{14, -20}, {41, 33}, 2, gold},
    {{-5, -3}, {37, 22}, 1.7F, navy},
    {{6, 24}, {17, -8}, 6.5F, rose},
    {{15.75F, 16}, {16.25F, 16.25F}, 5, gold}, // overlapping caps
    {{16, 16}, {16, 16}, 2.75F, navy},
    {{-4, 24}, {-1, 25}, 6, rose}, // only the cap enters the plot
    {{42, 18}, {37, 27}, 1.5F, gold},
};

bool check(bool reverse, bool layered) {
  raster::Batch batch;
  std::array<Lanes, width * height> pixels{};
  unsigned step = 0;
  for (auto s : strokes) {
    if (!step || !layered) {
      if (!batch.reset(width, height)) return false;
      pixels.fill({});
    }
    ++step;
    if (reverse) std::swap(s.a, s.b);
    const auto [r, g, b, a] = s.ink;
    batch.line(s.a, s.b, s.diameter, {r / 255.F, g / 255.F, b / 255.F, a / 255.F});
    for (unsigned y = 0; y < height; ++y) {
      for (unsigned x = 0; x < width; ++x) {
        auto& lanes = pixels[y * width + x];
        for (unsigned i = 0; i < lanes.size(); ++i) {
          const double u = static_cast<double>(x) + samples[i].x;
          const double v = static_cast<double>(y) + samples[i].y;
          if (inside(s, u, v)) blend(lanes[i], s.ink);
        }
        const auto expected = resolve(lanes);
        for (unsigned c = 0; c < 4; ++c) {
          const auto actual = batch.bitmap.pixels.at(y * batch.bitmap.stride + 4 * x + c);
          if (actual == expected[c]) continue;
          std::cerr << "stroke=" << step << " reverse=" << reverse << " layered=" << layered
                    << " pixel=" << x << ',' << y << " channel=" << c
                    << " expected=" << +expected[c] << " actual=" << +actual << '\n';
          return false;
        }
      }
    }
  }
  return true;
}
} // namespace

int main() {
  for (bool reverse : {false, true})
    for (bool layered : {false, true})
      if (!check(reverse, layered)) return 1;
  return 0;
}
