#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdlib>
#include <expected>
#include <ostream>

namespace cgpui_test {

struct ScreenColor {
  int r = 0;
  int g = 0;
  int b = 0;
};

enum class ScreenReadError { no_dc, invalid_pixel };
using ScreenSample = std::expected<ScreenColor, ScreenReadError>;

// CLR_INVALID has the same low 24 bits as white. Never decode it as a color,
// even for logging. Release only a DC actually acquired, including on failure.
template<class Acquire, class Read, class Release>
[[nodiscard]] ScreenSample read_screen_sample(POINT point, Acquire acquire, Read read, Release release) {
  const auto dc = acquire(nullptr);
  if (!dc) return std::unexpected(ScreenReadError::no_dc);
  const COLORREF color = read(dc, point.x, point.y);
  release(nullptr, dc);
  if (color == CLR_INVALID) return std::unexpected(ScreenReadError::invalid_pixel);
  return ScreenColor{GetRValue(color), GetGValue(color), GetBValue(color)};
}

[[nodiscard]] constexpr bool matches_screen_sample(const ScreenSample& sample, ScreenColor expected) {
  return sample && std::abs(sample->r - expected.r) <= 12 &&
         std::abs(sample->g - expected.g) <= 12 && std::abs(sample->b - expected.b) <= 12;
}

inline std::ostream& operator<<(std::ostream& out, const ScreenSample& sample) {
  if (!sample)
    return out << (sample.error() == ScreenReadError::no_dc
                       ? "GetDC(nullptr) failed" : "GetPixel returned CLR_INVALID");
  return out << sample->r << ' ' << sample->g << ' ' << sample->b;
}

} // namespace cgpui_test
