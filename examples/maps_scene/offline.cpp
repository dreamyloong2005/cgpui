#include "offline.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace lab::maps {
namespace {
using RGB = std::array<double, 3>;

RGB blend(RGB a, RGB b, double t) {
  t = std::clamp(t, 0.0, 1.0);
  for (unsigned i = 0; i < 3; ++i) a[i] += t * (b[i] - a[i]);
  return a;
}

// Local survey coordinates are continuous across the date line, measured
// in logical pixels at level 3. The island chain is entirely fictional.
struct Island { double x, y, rx, ry, tilt; };
constexpr Island coast[]{
    {-280, 103, 161, 86, -0.38}, {-342, 27, 81, 55, 0.4},
    {-189, 57, 57, 33, -0.25}, {-144, 145, 33, 17, 0.5},
    {-98, 87, 16, 12, -0.2}, {-81, 65, 7, 5, 0.3},
    {272, -100, 155, 77, -0.43}, {340, -42, 102, 50, 0.28},
    {174, -67, 48, 29, 0.4}, {104, -132, 42, 26, -0.2},
    {84, -65, 14, 12, 0.3}, {56, -98, 8, 5, 0.1},
    {-203, -170, 100, 51, 0.32}, {-130, -104, 36, 27, 0.45},
    {-309, -123, 25, 19, -0.4}, {174, 156, 114, 46, 0.42},
    {105, 190, 49, 26, -0.4}, {364, 110, 59, 37, -0.51},
    {-495, -251, 138, 176, 0.5}, {548, 310, 172, 260, -0.2},
    {3, -357, 180, 78, -0.1}, {-123, 359, 226, 91, -0.2}};

// Displace both coordinates independently, avoiding per-tile seeds or edges.
double drift(double at) {
  return 7 * std::sin(at / 20) + 3 * std::cos(at / 8) +
         1.5 * std::sin(at / 3.5) + 0.65 * std::sin(at / 1.82);
}

double elevation(double x, double y) {
  double height = -200;
  for (const auto& island : coast) {
    const auto dx = x - island.x;
    if (std::abs(dx) > island.rx + 200) continue;
    const auto u = dx / island.rx;
    const auto v = (y - island.y - island.tilt * dx) / island.ry;
    const auto d = (1 - u * u - v * v) * std::min(island.rx, island.ry);
    height = std::max(height, d);
  }
  return height;
}

RGB terrain(double x, double y, double height) {
  if (height < 0) {
    const auto wave = std::sin(x * std::numbers::pi / 64 + std::sin(y / 42));
    auto sea = blend({16, 55, 90}, {25, 81, 111}, 0.5 + 0.22 * wave);
    sea = blend(sea, {31, 119, 150}, 1 + height / 165);
    sea = blend(sea, {96, 197, 201}, 1 + height / 44);
    if (height > -7) return blend(sea, {201, 238, 218}, 1 + height / 7);
    // Three faint depth rings, not a rectangular tile grid.
    for (double depth : {17.0, 41.0, 84.0})
      sea = blend(sea, {166, 231, 233}, (1 - std::abs(height + depth) / 1.7) * 0.34);
    return sea;
  }
  if (height < 4) return blend({255, 240, 195}, {230, 220, 163}, height / 4);
  const auto ridge = 2 * std::sin(x / 11 + y / 13) + 3 * std::cos(y / 17);
  auto land = blend({190, 208, 144}, {73, 143, 108}, (height + ridge) / 60);
  land = blend(land, {38, 102, 88}, (height + ridge - 50) / 45);
  const auto line = std::abs(std::remainder(height + ridge, 13.0));
  land = blend(land, {45, 101, 81}, (1 - line / 1.15) * 0.33);
  // Paired road casing and fill. Keep routes inland and leave the strait open.
  const auto road = std::abs(y + x * 0.36 + 9 * std::sin(x / 33) - 7 * std::cos(y / 17));
  if (height > 7 && road < 2.3) {
    land = blend(land, {160, 125, 81}, 2.3 - road);
    land = blend(land, {255, 235, 184}, 1.35 - road);
  }
  return land;
}
} // namespace

std::string Offline::attribution() const { return "CGPUI · Fictional islands"; }

std::expected<cgpui::DecodedImageBitmap, std::string>
Offline::load(cgpui::maps::TileId id, std::stop_token stop) const {
  if (stop.stop_requested()) return std::unexpected("cancelled");
  if (id.z > 20 || id.x >= (1U << id.z) || id.y >= (1U << id.z))
    return std::unexpected("invalid XYZ address");
  cgpui::DecodedImageBitmap out{256, 256, 1024, cgpui::ImageFormat::rgba8_unorm, {}};
  out.pixels.resize(256 * 256 * 4);
  const auto step = 8.0 / (1U << id.z);
  std::array<double, 256> columns{}, drifts{};
  for (unsigned i = 0; i < 256; ++i) {
    columns[i] = std::remainder((256 * id.x + i + 0.5) * step, 2048.0);
    drifts[i] = drift(columns[i]);
  }
  auto pixel = out.pixels.begin();
  for (unsigned row = 0; row < 256; ++row) {
    if (stop.stop_requested()) return std::unexpected("cancelled");
    const auto y = (256 * id.y + row + 0.5) * step - 967;
    const auto dx = drift(y);
    for (unsigned i = 0; i < 256; ++i) {
      const auto x = columns[i];
      const auto color = terrain(x, y, elevation(x + dx, y + drifts[i]));
      for (auto component : color) *pixel++ = static_cast<std::uint8_t>(component + 0.5);
      *pixel++ = 255;
    }
  }
  return out;
}

} // namespace lab::maps
