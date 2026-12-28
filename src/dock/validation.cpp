#include "model_internal.hpp"

#include <algorithm>
#include <cmath>
#include <set>

namespace cgpui {

const DockTabs* DockLayout::tabs(DockNodeId group) const {
  const auto found = nodes.find(group);
  return found == nodes.end() ? nullptr : std::get_if<DockTabs>(&found->second);
}

DockNodeId DockLayout::group_of(PanelId panel) const {
  for (const auto& [id, node] : nodes) {
    const auto* group = std::get_if<DockTabs>(&node);
    if (group && std::ranges::find(group->panels, panel) != group->panels.end()) return id;
  }
  return 0;
}

DockWindowId DockLayout::window_of(DockNodeId node) const {
  // Public snapshots may be malformed. Bound traversal even before validation.
  for (std::size_t depth = 0; node && depth <= dock_detail::max_depth; ++depth) {
    for (const auto& [id, window] : windows)
      if (window.root == node) return id;
    const auto parent = std::ranges::find_if(nodes, [node](const auto& entry) {
      auto* split = std::get_if<DockSplit>(&entry.second);
      return split && (split->first == node || split->second == node);
    });
    if (parent == nodes.end()) break;
    node = parent->first;
  }
  return 0;
}

namespace {

struct Validation {
  const DockLayout& layout;
  std::set<DockNodeId> visited;
  std::set<PanelId> owned;
  bool focused = false;

  bool visit(DockNodeId id, DockNodeId focus, std::size_t depth, bool allow_empty) {
    if (!id || depth > dock_detail::max_depth || !visited.insert(id).second) return false;
    const auto it = layout.nodes.find(id);
    if (it == layout.nodes.end()) return false;
    if (const auto* split = std::get_if<DockSplit>(&it->second)) {
      return (split->axis == DockAxis::horizontal || split->axis == DockAxis::vertical) &&
             split->fraction > 0 && split->fraction < 1 &&
             visit(split->first, focus, depth + 1, false) &&
             visit(split->second, focus, depth + 1, false);
    }
    const auto& tabs = std::get<DockTabs>(it->second);
    if (id == focus) focused = true;
    if (tabs.panels.empty()) return allow_empty && !tabs.active;
    if (tabs.panels.size() > dock_detail::max_panels - owned.size()) return false;
    for (auto panel : tabs.panels)
      if (!panel || !owned.insert(panel).second) return false;
    return std::ranges::find(tabs.panels, tabs.active) != tabs.panels.end();
  }
};

} // namespace

bool DockLayout::valid() const {
  if (!windows.contains(dock_main) || windows.size() > dock_detail::max_windows ||
      nodes.size() > dock_detail::max_nodes) return false;
  Validation check{*this};
  for (const auto& [id, window] : windows) {
    check.focused = false;
    const auto [p, s] = window.bounds;
    if (!id || !(std::abs(p.x) <= 1e6F && std::abs(p.y) <= 1e6F &&
                 s.width > 0 && s.width <= 65536 && s.height > 0 && s.height <= 65536) ||
        !check.visit(window.root, window.focus, 0, id == dock_main) ||
        !check.focused) return false;
  }
  return check.visited.size() == nodes.size();
}

} // namespace cgpui
