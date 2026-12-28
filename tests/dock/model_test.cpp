#include "cgpui/dock/session.hpp"
#include "cgpui/dock/persistence.hpp"

#include <iostream>
#include <set>
#include <stdexcept>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  bool allow = false;
  std::set<DockWindowId> live;
  DockSession dock({{1, "A"}, {2, "B"}, {3, "C"}, {4, "D"}, {5, "E"}, {6, "F", false, false}},
      {.open = [&](DockWindowId id, Rect) { return allow && live.insert(id).second; },
       .retire = [&](DockWindowId id) { live.erase(id); },
       .confirm_close = [&](PanelId) { return allow; }});
  const auto& layout = dock.layout();
  CHECK(dock.move(1, {1, DockEdge::left}));
  CHECK(dock.move(2, {layout.group_of(1)}));
  CHECK(dock.move(6, {1, DockEdge::right}));
  CHECK(dock.move(5, {layout.group_of(6), DockEdge::center, 0}));
  CHECK(layout.nodes.size() == 5 && layout.valid());
  CHECK(dock.move(3, {layout.group_of(5)}));
  CHECK(layout.tabs(layout.group_of(3))->panels.back() == 3);
  const auto before = encode_dock_layout(layout);
  CHECK(!dock.detach(3) && !dock.close(3) && !dock.move(4, {1, DockEdge::top}));
  CHECK(encode_dock_layout(layout) == before && live.empty());
  allow = true;
  CHECK(!dock.close(6) && !dock.move(42, {1}) && !dock.move(1, {999}));
  CHECK(dock.move(2, {1, DockEdge::bottom}));
  CHECK(dock.move(2, {.group = 1, .edge = DockEdge::top, .outer = true}));
  CHECK(std::get<DockSplit>(layout.nodes.at(layout.windows.at(1).root)).first == layout.group_of(2));
  CHECK(dock.close(2) && layout.nodes.size() == 5);
  for (int cycle = 0; cycle < 100; ++cycle) {
    CHECK(dock.detach(3) && live.size() == 1 && layout.valid());
    CHECK(dock.move(3, {layout.group_of(5)}));
    CHECK(live.empty() && layout.valid() && layout.windows.size() == 1);
  }
  CHECK(dock.detach(5, DockWindow{}.bounds, true));
  const auto floating = layout.window_of(layout.group_of(5));
  CHECK(floating != dock_main && layout.window_of(layout.group_of(6)) == floating);
  CHECK(dock.move(6, {layout.group_of(5), DockEdge::top}));
  CHECK(dock.return_window(floating) && layout.valid() && live.empty());
  CHECK(dock.restore(*decode_dock_layout(before)));
  CHECK(encode_dock_layout(layout) == before);
  CHECK(dock.detach(1) && dock.detach(2));
  auto saved = layout;
  CHECK(dock.restore(*decode_dock_layout(before)) && live.empty());
  DockSession partial({{1}, {2}, {3}, {4}, {5}, {6}},
      {.open = [&](DockWindowId id, Rect) { return live.empty() && live.insert(id).second; },
       .retire = [&](DockWindowId id) { live.erase(id); }});
  CHECK(!partial.restore(saved) && live.empty() && partial.layout().windows.size() == 1);
  DockSession throwing({{1}, {2}, {3}, {4}, {5}, {6}},
      {.open = [&](DockWindowId id, Rect) {
         if (!live.empty()) throw std::runtime_error("open failed");
         return live.insert(id).second;
       },
       .retire = [&](DockWindowId id) { live.erase(id); }});
  try {
    throwing.restore(saved);
    return 2;
  } catch (const std::runtime_error&) {
    CHECK(live.empty() && throwing.layout().windows.size() == 1 && throwing.select(2));
  }
  CHECK(throwing.detach(2, DockWindow{}.bounds, true));
  CHECK(throwing.layout().tabs(1)->panels.empty() && throwing.return_window(2));
  CHECK(throwing.layout().tabs(1)->panels.size() == 6 && live.empty());
  return 0;
}
