#pragma once

#include "probe.hpp"

namespace studio_probe {

// Both the ocean and the PDF patch must survive composition in the same
// submitted frame. The coral marker alone would also pass on missing tiles.
inline bool composed(const CaptureTicket& capture, const Panels& panels) {
  const auto pixels = capture.pixels();
  const auto frame = capture.frame();
  const auto page = panels.book.reader.status();
  if (!pixels || !pixels->valid() || !frame || frame->viewport.width <= 0 ||
      frame->viewport.height <= 0 || page.page != 299 || page.pages != 300) return false;
  const auto beacon = panels.atlas.map.camera().project({179.5, 10});
  const auto [p, size] = page.page_bounds;
  const Point patch{p.x + size.width * 70 / 612, p.y + size.height * 60 / 792};
  int marker = 0, water = 0, pdf = 0;
  for (int y = -2; y <= 2; ++y) for (int x = -2; x <= 2; ++x) {
    const auto sample = [&](Point center) {
      return pixels->pixel_rgba8(static_cast<unsigned>((center.x + x) * pixels->width / frame->viewport.width),
                                 static_cast<unsigned>((center.y + y) * pixels->height / frame->viewport.height));
    };
    const auto a = sample(beacon), b = sample({beacon.x, beacon.y - 84}), c = sample(patch);
    if (!a || !b || !c) return false;
    const auto [r, g, blue, alpha] = *a;
    const auto [wr, wg, wb, wa] = *b;
    const auto [pr, pg, pb, pa] = *c;
    if (alpha && r > g + 65 && r > blue + 80) ++marker;
    if (wa && wg > wr + 24 && wb > wr + 55 && wb > wg + 10) ++water;
    if (pa && pr > pg + 55 && pr > pb + 55) ++pdf;
  }
  std::cout << "marker_pixels=" << marker << " ocean_pixels=" << water << " page_pixels=" << pdf << '\n';
  return marker >= 16 && water >= 20 && pdf >= 20;
}

} // namespace studio_probe
