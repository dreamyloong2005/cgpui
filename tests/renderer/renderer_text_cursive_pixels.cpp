#include "renderer_text_cursive_pixels.hpp"

#include <iostream>

namespace cgpui_test {
bool verify_cursive_pixels(const cgpui::RendererFramePixels& pixels, unsigned row,
                           const char* name, float scale, bool joiner_controls) {
  constexpr auto side = cursive_tile_side;
  if (!pixels.valid() || pixels.width != (joiner_controls ? 5 : 3) * side ||
      pixels.height % side || row >= pixels.height / side) return false;
  unsigned isolated_ink = 0, ink = 0, contrast = 0, mismatch = 0, joined = 0, broken = 0;
  for (unsigned y = row * side; y < (row + 1) * side; ++y) {
    for (unsigned x = 0; x < side; ++x) {
      const auto single = pixels.pixel_rgba8(x, y);
      const auto control = pixels.pixel_rgba8(side + x, y);
      const auto rich = pixels.pixel_rgba8(2 * side + x, y);
      if (!single || !control || !rich) return false;
      if ((*single)[0] > 32) ++isolated_ink;
      if ((*rich)[0] > 32) ++ink;
      if (((*single)[0] > 32) != ((*control)[0] > 32)) ++contrast;
      if (*rich != *control) ++mismatch;
      if (joiner_controls) {
        if (pixels.pixel_rgba8(3 * side + x, y) != control) ++joined;
        if (pixels.pixel_rgba8(4 * side + x, y) != single) ++broken;
      }
    }
  }
  std::cout << "cursive " << name << " scale=" << scale << " ink=" << ink
            << " contrast=" << contrast << " mismatch=" << mismatch;
  if (joiner_controls) std::cout << " zwj=" << joined << " zwnj=" << broken;
  std::cout << '\n';
  return isolated_ink >= 20 && ink >= 20 && contrast >= 5 && !mismatch && !joined && !broken;
}
} // namespace cgpui_test
