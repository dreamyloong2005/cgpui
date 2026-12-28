#include "renderer_text_cursive_pixels.hpp"

#include <limits>

namespace {
using namespace cgpui_test;
constexpr auto side = cursive_tile_side;

// Fixed data checks only the comparison, never font or renderer coverage.
bool check(bool extended) {
  cgpui::RendererFramePixels image{.width = side * (extended ? 5U : 3U), .height = side * 2};
  image.rgba8.resize(image.width * image.height * 4);
  const auto valid = [&](unsigned row) {
    return verify_cursive_pixels(image, row, "fixture", 1, extended);
  };
  const auto pixel = [&](unsigned col, unsigned x) {
    return (side * image.width + side * col + x) * 4;
  };
  const auto paint = [&](unsigned col, unsigned count) {
    for (unsigned x = 0; x < side; ++x) image.rgba8[pixel(col, x)] = x < count ? 33 : 32;
  };
  const auto controls = [&](unsigned isolated, unsigned medial) {
    paint(0, isolated);
    paint(1, medial);
    paint(2, medial);
    if (extended) {
      paint(3, medial);
      paint(4, isolated);
    }
  };
  controls(20, 25);
  if (!valid(1) || valid(0) || valid(2) || valid(std::numeric_limits<unsigned>::max()) ||
      verify_cursive_pixels(image, 1, "wrong width", 1, !extended)) return false;
  for (unsigned col = 2; col < image.width / side; ++col) {
    for (unsigned channel = 0; channel < 4; ++channel) {
      const auto index = pixel(col, side - 1) + channel;
      image.rgba8[index] ^= 1;
      if (valid(1)) return false;
      image.rgba8[index] ^= 1;
    }
  }
  controls(19, 24);
  if (valid(1)) return false;
  controls(24, 19);
  if (valid(1)) return false;
  controls(21, 25);
  if (valid(1)) return false;
  controls(25, 20);
  if (!valid(1)) return false;
  image.rgba8.pop_back();
  return !valid(1);
}
} // namespace

int main() { return check(false) && check(true) ? 0 : 1; }
