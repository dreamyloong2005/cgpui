#include "reference.hpp"
#include "comparison.hpp"

#include <algorithm>

namespace {
using namespace lab::filters;

bool replacement_matches() {
  cgpui::RendererFramePixels frame{.width = 60, .height = 20};
  frame.rgba8.resize(frame.width * frame.height * 4);
  const auto paint = [&](unsigned offset, const Grid& image) {
    for (unsigned y = 0; y < frame.height; ++y) {
      for (unsigned x = 0; x < 28; ++x) {
        const auto pixel = over(image, x, y, 4, false, 0);
        std::ranges::copy(pixel, frame.rgba8.begin() + (y * frame.width + offset + x) * 4);
      }
    }
  };
  const auto fresh = filter(recolored(), .25, .125);
  const auto stale = filter(pattern(), .25, .125);
  const auto adjacent = filter(alternate(), 0, .5);
  if (over(fresh, 0, 0, 4, false, 0) != Pixel{0,150,0,255}) return false;
  paint(0, fresh);
  paint(32, adjacent);
  if (!compare_replacement(frame)) return false;
  paint(0, stale);
  if (compare_replacement(frame)) return false;
  paint(0, fresh);
  paint(32, fresh);
  return !compare_replacement(frame);
}
} // namespace

int main() {
  using namespace lab::filters;
  Grid input{};
  input.fill({255, 0, 255, 0});
  input[0] = {255, 0, 0, 128};
  const auto edge = filter(input, .25, .125);
  // The top-left tap is clamped, not transparent or repeated from the other edge.
  if (edge[0] != Pixel{255, 0, 0, 84} || edge[1] != Pixel{255, 0, 0, 28} ||
      edge[width] != Pixel{255, 0, 0, 12} || edge[width + 1] != Pixel{255, 0, 0, 4} ||
      edge[2] != Pixel{} || edge.back() != Pixel{}) return 1;
  if (over(edge, 0, 0, 4, false, 255) != Pixel{255, 171, 171, 255}) return 2;
  if (over(edge, 3, 0, 4, true, 0) != Pixel{63, 0, 0, 255}) return 3;

  // Horizontal premultiplied red rounds to 1 in RGBA8, not 0.502.
  Grid dim{};
  dim[1] = {8, 0, 0, 32};
  if (filter(dim, .25, 0)[1] != Pixel{16, 0, 0, 16}) return 4;
  if (!replacement_matches()) return 5;
  return 0;
}
