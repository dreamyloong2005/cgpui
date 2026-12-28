#include "host_internal.hpp"

#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <array>

namespace cgpui {

bool DockHost::State::shortcut(const KeyboardKey& key, const WindowRuntimeContext& cx) {
  if (key.action != KeyAction::pressed || !key.modifiers.control ||
      key.modifiers.alt || panes.empty()) return false;
  const auto& layout = session.layout();
  if (!layout.windows.contains(window)) return false;
  auto group = layout.windows.at(window).focus;
  const auto owner = cx.input_state().keyboard_focus_element_owner;
  for (const auto& [id, strip] : strips)
    if (strip.element_id() == owner) group = id;
  const auto* tabs = layout.tabs(group);
  if (!tabs || !tabs->active) return false;
  const auto active = tabs->active;
  const bool shift = key.modifiers.shift;
  const auto code = key.key_code;
  if (code >= 37 && code <= 40) {
    constexpr std::array edges{DockEdge::left, DockEdge::top, DockEdge::right, DockEdge::bottom};
    session.move(active, {.group = group, .edge = edges[code - 37], .outer = shift});
  } else if (code == 33 || code == 34 || code == 9) {
    const auto wrap = [](std::size_t i, std::size_t n, bool back) {
      return (i + (back ? n - 1 : 1)) % n;
    };
    if (code != 9 && shift) {
      const auto index = std::ranges::find(tabs->panels, active) - tabs->panels.begin();
      session.move(active, {group, DockEdge::center, wrap(index, tabs->panels.size(), code == 33)});
    } else if (panes.size() > 1) {
      const auto i = std::ranges::find(panes, group, &DockPane::group) - panes.begin();
      const auto& next = panes[wrap(i, panes.size(), code == 9 ? shift : code == 33)];
      if (code == 9) session.select(next.active);
      else session.move(active, {next.group});
    }
  } else if (code == 13) {
    session.maximize(group);
  } else if (code == 'W') {
    session.close(active);
  } else if (code == 'F') {
    session.detach(active, {DockWindow{}.bounds.origin, options.floating_size}, shift);
  } else if (code == 'M') {
    auto next = shift ? layout.windows.upper_bound(window) : layout.windows.begin();
    if (next == layout.windows.end()) next = layout.windows.begin();
    if (next->first != window) session.move(active, {next->second.focus});
  } else return false;
  request_focus = true;
  return true;
}

} // namespace cgpui
