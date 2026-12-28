#include "comparison.hpp"
#include "reference.hpp"

#include "../support/linear_pixel_check.hpp"

namespace lab::filters {

bool compare(const cgpui::RendererFramePixels& capture, unsigned scale) {
  cgpui_test::LinearPixelCheck check{capture, "filter"};
  const auto base = filter(pattern(), .25, .125);
  const auto vertical = filter(alternate(), 0, .5);
  constexpr Pixel black{0,0,0,255}, green{0,255,0,255};
  for (unsigned y = 0; y < height * 4 * scale; ++y) {
    for (unsigned x = 0; x < width * 4 * scale; ++x) {
      if (!check.match(x, y, over(base, x, y, 4 * scale, false, 0))) return false;
      const auto clipped = x < 4 * scale ? black : over(vertical, x, y, 4 * scale, false, 0);
      if (!check.match(x + 96 * scale, y, clipped)) return false;
    }
  }
  for (unsigned y = 0; y < height * 8 * scale; ++y) {
    for (unsigned x = 0; x < width * 8 * scale; ++x) {
      const bool overlay = x >= 28 * scale && x < 36 * scale && y >= 8 * scale && y < 20 * scale;
      const auto p = overlay ? green : over(base, x, y, 8 * scale, true, 255);
      if (!check.match(x + 32 * scale, y, p)) return false;
    }
  }
  if (!check.match(4 * scale, 52 * scale, green)) return false;
  std::cout << "filter.reference scale=" << scale << " pixels=" << check.count
            << " max_linear_byte_error=" << check.peak << '\n';
  return true;
}

bool compare_replacement(const cgpui::RendererFramePixels& capture) {
  cgpui_test::LinearPixelCheck check{capture, "filter.replacement"};
  const auto fresh = filter(recolored(), .25, .125);
  const auto retained = filter(alternate(), 0, .5);
  for (unsigned y = 0; y < height * 4; ++y) {
    for (unsigned x = 0; x < width * 4; ++x) {
      if (!check.match(x, y, over(fresh, x, y, 4, false, 0)) ||
          !check.match(x + 32, y, over(retained, x, y, 4, false, 0))) return false;
    }
  }
  std::cout << "filter.replacement pixels=" << check.count << " max_linear_byte_error=" << check.peak << '\n';
  return true;
}

} // namespace lab::filters
