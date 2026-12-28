#pragma once

#include "cgpui/renderer/renderer_frame_pixels.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>

namespace cgpui_test {

inline int linear_byte(std::uint8_t v) {
  const auto s = v / 255.0;
  return static_cast<int>(std::lround(255 * (s <= .04045 ? s / 12.92 : std::pow((s + .055) / 1.055, 2.4))));
}

struct LinearPixelCheck {
  const cgpui::RendererFramePixels& capture;
  const char* probe;
  unsigned count = 0;
  int peak = 0;

  bool match(unsigned x, unsigned y, const std::array<std::uint8_t, 4>& expected, int tolerance = 4) {
    auto actual = capture.pixel_rgba8(x, y);
    if (!actual) return false;
    ++count;
    for (unsigned i = 0; i < 4; ++i) {
      const int value = i < 3 && capture.encoding == cgpui::RendererFramePixelEncoding::srgb
          ? linear_byte((*actual)[i]) : (*actual)[i];
      const int difference = std::abs(value - expected[i]);
      peak = std::max(peak, difference);
      // Allow UNORM conversion, sampler interpolation, blending and surface encoding.
      if (difference > (i == 3 ? 0 : tolerance)) {
        std::cerr << probe << " mismatch x=" << x << " y=" << y << " channel=" << i
                  << " expected=" << +expected[i] << " actual=" << value << '\n';
        return false;
      }
    }
    return true;
  }
};
} // namespace cgpui_test
