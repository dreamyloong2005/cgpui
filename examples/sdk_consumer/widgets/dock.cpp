#include "cgpui/dock/host.hpp"
#include "cgpui/dock/persistence.hpp"

#include <iostream>

int main() {
  using namespace cgpui;
  DockSession session({{1, "Project"}, {2, "Editor"}, {3, "Notes"}});
  DockHost host(session);
  const Rect bounds{{}, {800, 480}};
  const auto theme = workbench_theme({});
  host.layout(bounds, {1.5F}, theme);
  const auto preview = host.hit_test(2, {775, 240});
  if (!preview || preview->drop.edge != DockEdge::right ||
      !session.move(2, preview->drop)) return 1;
  host.layout(bounds, {1.5F}, theme);
  if (host.panes().size() != 2 || host.panes().back().active != 2 ||
      !host.tab_rect(3)) return 2;

  const auto saved = encode_dock_layout(session.layout());
  const auto revision = session.revision();
  // No native window factory: a failed detach cannot remove the editor.
  if (session.detach(2) || session.revision() != revision ||
      encode_dock_layout(session.layout()) != saved) return 3;
  if (!session.move(2, {session.layout().group_of(1)}) ||
      session.layout().group_of(2) != session.layout().group_of(1)) return 4;
  const auto decoded = decode_dock_layout(saved);
  if (!decoded || decode_dock_layout(saved + "invalid") ||
      !session.restore(*decoded) || encode_dock_layout(session.layout()) != saved) return 5;
  std::cout << "sdk_dock_consumer: split, failed detach, merge and restore verified\n";
  return 0;
}
