#include "cases.hpp"
#include "../support/linear_pixel_check.hpp"

namespace lab::meshes {
namespace {
using Pixel = std::array<std::uint8_t, 4>;
constexpr Pixel black{0,0,0,255}, green{0,255,0,255}, white{255,255,255,255};

// Analytic coverage at pixel centers; the oracle does not read the submitted
// buffers, pipeline states, shader bytecode or GPU counters.
Pixel sample(Mode mode, int x, int y) {
  const bool shift = mode == Mode::shifted || mode == Mode::mirror_shifted;
  const bool mirror = mode == Mode::mirror || mode == Mode::mirror_shifted;
  if (shift) { x -= 2; y -= 2; }
  if (mirror) x = 31 - x;
  const bool far = x >= 2 && x < 22 && y >= 2 && y < 20;
  const bool near = x >= 8 && x < 28 && y >= 8 && y < 26;
  const bool far_wins = mode == Mode::no_write || mode == Mode::always || mode == Mode::equal_less;
  auto p = black;
  if (near && !(far && far_wins)) {
    if (mode == Mode::blend || mode == Mode::reverse_blend) {
      p[0] = 128;
      if (far && mode == Mode::blend) p[2] = 128;
    } else p[0] = 255;
  } else if (far) p[2] = 255;
  if (mirror) std::swap(p[0], p[2]);
  if (shift && p[0]) p[0] = 128;
  return p;
}
} // namespace

bool compare(const cgpui::RendererFramePixels& pixels, const Row& row, unsigned scale) {
  cgpui_test::LinearPixelCheck check{pixels, "mesh"};
  for (unsigned v = 0; v < 68 * scale; ++v) {
    for (unsigned u = 0; u < 140 * scale; ++u) {
      const unsigned x = u / scale, y = v / scale;
      auto expected = white;
      if (y < 32 && x % 36 < 32 && x < 136)
        expected = sample(row[x / 36].mode, x % 36, y);
      if (x < 32 && y >= 36) expected = sample(row[0].mode, x, y - 36);
      if (x >= 44 && x < 52 && y >= 44 && y < 52) expected = green;
      if (x >= 14 && x < 18 && y >= 48 && y < 56) expected = green;
      if (!check.match(u, v, expected)) return false;
    }
  }
  std::cout << "mesh.reference scale=" << scale << " pixels=" << check.count
            << " max_linear_byte_error=" << check.peak << '\n';
  return true;
}

} // namespace lab::meshes
