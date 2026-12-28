#pragma once

#include <cstddef>
#include <istream>
#include <stdexcept>
#include <string>
#include <vector>

namespace flex_wpt {

struct PaintBand { int from, to, rgb; };

// The supported transitions are exactly one CSS pixel between two legacy
// opaque sRGB stops. Evaluate at the pixel centre, including odd channel sums.
inline int band_midpoint(int left, int right) {
  int rgb = 0;
  for (int shift : {0, 8, 16}) {
    const int sum = ((left >> shift) & 255) + ((right >> shift) & 255);
    rgb |= ((sum + 1) / 2) << shift;
  }
  return rgb;
}

inline std::vector<PaintBand> read_paint_bands(
    std::istream& in, const std::string& axis, bool repeat, std::size_t count) {
  std::vector<PaintBand> bands;
  int end = 0;
  if (axis == "transitions") {
    int first;
    if (repeat || count < 2 || !(in >> end >> first) || end || first < 0 || first > 0xffffff)
      throw std::runtime_error("invalid gradient origin");
    for (std::size_t i = 1; i < count; ++i) {
      int stop, rgb;
      if (!(in >> stop >> rgb) || stop <= end || stop > 2048 || rgb < 0 || rgb > 0xffffff ||
          (rgb != first && stop != end+1))
        throw std::runtime_error("invalid gradient transition");
      bands.push_back({end, stop, band_midpoint(first, rgb)});
      end = stop;
      first = rgb;
    }
    return bands;
  }
  if (axis != "bottom" && axis != "right" && axis != "percent")
    throw std::runtime_error("invalid gradient axis");
  for (std::size_t i = 0; i < count; ++i) {
    PaintBand b{};
    if (!(in >> b.from >> b.to >> b.rgb) || b.from != end || b.to <= b.from ||
        b.to > 2048 || b.rgb < 0 || b.rgb > 0xffffff)
      throw std::runtime_error("invalid gradient stops");
    bands.push_back(b);
    end = b.to;
  }
  if (axis == "percent" && (end != 100 || repeat))
    throw std::runtime_error("invalid relative stops");
  return bands;
}

} // namespace flex_wpt
