#include "cgpui/dock/persistence.hpp"
#include "cgpui/dock/session.hpp"

#include <array>
#include <limits>

int main() {
  using namespace cgpui;
  DockSession dock({{1}, {2}, {3}});
  if (!dock.move(2, {1, DockEdge::left}) || !dock.resize(3, 0.33333334F) ||
      !dock.select(3) || !dock.maximize(1)) return 1;
  const auto saved = encode_dock_layout(dock.layout());
  auto restored = decode_dock_layout(saved);
  if (!restored || encode_dock_layout(*restored) != saved ||
      !restored->windows.at(1).maximized || restored->tabs(1)->active != 3) return 2;
  for (const auto& bad : {std::string{}, saved + "extra", saved.substr(0, saved.size() - 3),
                          std::string("CGPUI-DOCK 2 0 0"), std::string("CGPUI-DOCK 1 1 4294967295"),
                          std::string("CGPUI-DOCK 1 1 1 W 1 1 1 0 0 0 99 99 T 1 2 999999")})
    if (decode_dock_layout(bad)) return 3;
  auto bad = *restored;
  std::get<DockSplit>(bad.nodes.at(3)).first = 3;
  if (bad.valid() || dock.restore(bad)) return 4;
  bad = *restored;
  std::get<DockTabs>(bad.nodes.at(1)).panels.push_back(2);
  if (bad.valid()) return 5;
  bad = *restored;
  std::get<DockTabs>(bad.nodes.at(1)).panels.push_back(100);
  if (!bad.valid() || dock.restore(bad)) return 6;
  bad = *restored;
  std::get<DockSplit>(bad.nodes.at(3)).fraction = std::numeric_limits<float>::quiet_NaN();
  if (bad.valid() || encode_dock_layout(dock.layout()) != saved) return 7;
  const std::array displays{Rect{{0, 0}, {900, 600}}, Rect{{-1200, 0}, {1200, 800}}};
  const Rect old{{-1100, 60}, {1050, 700}};
  if (fit_dock_window(old, displays).origin.x != -1100) return 8;
  const auto moved = fit_dock_window(old, std::span(displays).first(1));
  if (moved.origin.x != 0 || moved.origin.y != 0 || moved.size.width != 900 ||
      moved.size.height != 600) return 9;
}
