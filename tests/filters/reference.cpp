#include "reference.hpp"

#include <algorithm>
#include <cmath>

namespace lab::filters {

Grid pattern() {
  // Asymmetric, including a fully transparent corner with colored hidden RGB.
  constexpr Pixel r{255,0,0,192}, b{0,0,255,128}, g{0,255,0,64},
      w{255,255,255,255}, t{255,0,255,0};
  return {r,t,g,g,t,b,w,
          r,r,t,t,b,b,g,
          t,b,t,r,g,t,t,
          g,b,b,t,r,t,t,
          w,w,t,g,g,t,t};
}

Grid alternate() {
  auto image = pattern();
  std::reverse(image.begin(), image.end());
  return image;
}

Grid recolored() {
  auto image = pattern();
  for (auto& p : image) p = {p[2], p[0], p[1], p[3]};
  return image;
}

std::vector<std::uint8_t> bytes(const Grid& image) {
  std::vector<std::uint8_t> rgba;
  for (const auto& p : image) rgba.insert(rgba.end(), p.begin(), p.end());
  return rgba;
}

namespace {
using Color = std::array<double, 4>;

std::uint8_t byte(double n) {
  return static_cast<std::uint8_t>(std::clamp(std::lround(n), 0L, 255L));
}

const Pixel& at(const Grid& image, int x, int y) {
  return image[std::clamp(y, 0, height - 1) * width + std::clamp(x, 0, width - 1)];
}

Color taps(const Grid& src, int x, int y, double side, bool first) {
  Color sum{};
  for (int d : {-1, 0, 1}) {
    const Pixel p = first ? at(src, x + d, y) : at(src, x, y + d);
    const double weight = d ? side : 1 - 2 * side;
    for (int i = 0; i < 4; ++i)
      sum[i] += weight * p[i] * (first && i < 3 ? p[3] / 255.0 : 1.0);
  }
  return sum;
}
} // namespace

Grid filter(const Grid& source, double horizontal, double vertical) {
  Grid scratch{}, result{};
  for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) {
    const Color h = taps(source, x, y, horizontal, true);
    std::transform(h.begin(), h.end(), scratch[y * width + x].begin(), byte);
  }
  for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) {
    const Color v = taps(scratch, x, y, vertical, false);
    auto& p = result[y * width + x];
    if (v[3] > 0) {
      for (int i = 0; i < 3; ++i) p[i] = byte(255 * v[i] / v[3]);
      p[3] = byte(v[3]);
    }
  }
  return result;
}

Pixel over(const Grid& image, unsigned x, unsigned y, unsigned zoom, bool linear, int background) {
  const double u = (x + .5) / zoom - .5, v = (y + .5) / zoom - .5;
  const int ix = static_cast<int>(std::floor(u)), iy = static_cast<int>(std::floor(v));
  Color sample{};
  for (int i = 0; i < 4; ++i) {
    const auto row = [&](int j) {
      return std::lerp(double(at(image, ix, j)[i]), double(at(image, ix + 1, j)[i]), u - ix);
    };
    sample[i] = linear ? std::lerp(row(iy), row(iy + 1), v - iy) : at(image, x / zoom, y / zoom)[i];
  }
  Pixel out{0, 0, 0, 255};
  for (int i = 0; i < 3; ++i) out[i] = byte(std::lerp(double(background), sample[i], sample[3] / 255));
  return out;
}

} // namespace lab::filters
