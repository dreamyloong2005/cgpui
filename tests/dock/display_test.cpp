#include "cgpui/dock/display.hpp"

#include <array>
#include <cmath>

int main() {
  using namespace cgpui;
  const DockClient left{{-1440, -200}, 1.5F};
  const DockClient right{{20, 40}, 1};
  const auto p = left.to_desktop({1000, 200});
  const auto q = right.from_desktop(p);
  if (q.x != 40 || q.y != 60) return 1;
  const auto back = left.from_desktop(right.to_desktop(q));
  if (back.x != 1000 || back.y != 200) return 2;

  const std::array screens{DockDisplay{{{0, 0}, {1600, 860}}, 1},
                           DockDisplay{{{-1440, -200}, {1440, 1080}}, 1.5F}};
  const Rect saved{{-1280, -140}, {1220, 960}};
  const Size border{16, 40};
  const auto fit = constrain_dock_frame(saved, border, screens);
  if (fit.origin.x != -1440 || fit.origin.y != -200 ||
      fit.size.width != 944 || fit.size.height != 680) return 3;
  auto again = constrain_dock_frame(fit, border, screens);
  if (again.origin.x != fit.origin.x || again.size.width != fit.size.width) return 4;
  auto unplugged = constrain_dock_frame(saved, border, std::span(screens).first(1));
  if (unplugged.origin.x != 0 || unplugged.origin.y != 0 ||
      unplugged.size.width != 1220 || unplugged.size.height != 820) return 5;
  const auto keep = constrain_dock_frame(saved, border, {});
  if (keep.origin.x != -1280 || keep.size.height != 960) return 6;
  const auto at_seam = constrain_dock_frame({{0, 20}, {300, 200}}, border, screens);
  if (at_seam.origin.x != 0) return 7;
}
