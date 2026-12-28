#pragma once

#include <array>
#include <cmath>

namespace lab::media::probe {

// Sample only the centers of flat blocks. All patches have to agree on a
// single transfer (original bytes, linear -> sRGB, or sRGB -> linear).
inline bool mjpeg_pixels(unsigned frame, const auto& at) {
  if (frame != 0 && frame != 25) return false;
  std::array<bool, 3> match{true, true, true};
  const auto channel = [&](int actual, int value) {
    const auto v = value / 255.0;
    const auto encoded = v <= 0.0031308 ? 12.92 * v : 1.055 * std::pow(v, 1.0 / 2.4) - 0.055;
    const auto linear = v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    match[0] = match[0] && std::abs(actual - value) <= 2;
    match[1] = match[1] && std::abs(actual - std::lround(encoded * 255)) <= 2;
    match[2] = match[2] && std::abs(actual - std::lround(linear * 255)) <= 2;
  };
  const auto rgb = [&](unsigned x, unsigned y, int r, int g, int b) {
    const auto pixel = at(x, y);
    if (!pixel || (*pixel)[3] != 255) return false;
    channel((*pixel)[0], r);
    channel((*pixel)[1], g);
    channel((*pixel)[2], b);
    return match[0] || match[1] || match[2];
  };
  // At the two paused timestamps, the pulse is white and exactly one
  // of the first two segments is amber. The other one must be teal.
  if (!rgb(4, 4, 48, 48, 48) || !rgb(4, 76, 16, 16, 16) || !rgb(108, 36, 240, 240, 240) ||
      !rgb(frame ? 36 : 20, 4, 252, 224, 81) || !rgb(frame ? 20 : 36, 4, 27, 85, 87)) return false;
  for (unsigned i = 0; i < 8; ++i) {
    const int gray = frame & (1u << i) ? 224 : 40;
    if (!rgb(12 + 8 * i, 36, gray, gray, gray)) return false;
  }
  return true;
}

} // namespace lab::media::probe
