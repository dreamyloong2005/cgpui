#pragma once

#include "flex_wpt_paint_box.hpp"
#include "grid_wpt_protocol.hpp"
#include <algorithm>

namespace flex_wpt::panel_detail {

// Test-host brush for the three opaque sRGB stops, evaluated on the live
// clipped draw. Use the original border box for the ellipse, never the crop.
inline void overflow_radial(std::ostream& out, const cgpui::PaintCommand& cmd, std::istream& in) {
  int stops[3], percent;
  if (!(in >> percent >> stops[0] >> stops[1] >> stops[2]) || percent <= 0 || percent >= 100 ||
      !cmd.clip_rect || cmd.kind != cgpui::PaintCommandKind::solid_rect ||
      box_rgb(cmd.solid_rect.color) != stops[0])
    throw std::runtime_error("invalid overflow brush");
  for (auto rgb : stops)
    if (rgb < 0 || rgb > 0xffffff) throw std::runtime_error("invalid overflow stop");
  const auto [p, s] = cmd.solid_rect.rect;
  const auto [origin, size] = *cmd.clip_rect;
  for (float n : {p.x, p.y, s.width, s.height, origin.x, origin.y, size.width, size.height})
    if (!std::isfinite(n) || std::abs(n) > 512 || std::floor(n) != n)
      throw std::runtime_error("invalid radial paint bounds");
  if (p.x > origin.x || p.y > origin.y || p.x+s.width < origin.x+size.width ||
      p.y+s.height < origin.y+size.height || std::min(size.width, size.height) <= 0)
    throw std::runtime_error("uncovered radial clip");
  const double center = s.height * percent / 100.;
  const double side = std::max(center, s.height-center);
  std::string pixels;
  for (int y = 0; y < size.height; ++y) {
    const double dy = (origin.y + y + .5 - p.y - center) / side;
    for (int x = 0; x < size.width; ++x) {
      const double dx = (origin.x + x + .5 - p.x - s.width) / s.width;
      const double t = std::min(2., std::sqrt(2. * (dx*dx + dy*dy)));
      int i = t >= 1.;
      for (int shift : {16, 8, 0}) {
        const int a = (stops[i] >> shift) & 255, b = (stops[i+1] >> shift) & 255;
        pixels.push_back(static_cast<char>(std::lround(a + (t-i)*(b-a))));
      }
    }
  }
  out << "radial " << grid_wpt::encode(pixels);
}

} // namespace flex_wpt::panel_detail
