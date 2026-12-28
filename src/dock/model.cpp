#include "model_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::dock_detail {
namespace {

DockNodeId first_group(const DockLayout& layout, DockNodeId node) {
  while (const auto* split = std::get_if<DockSplit>(&layout.nodes.at(node)))
    node = split->first;
  return node;
}

void replace_child(DockLayout& layout, DockWindow& window, DockNodeId from, DockNodeId to) {
  if (window.root == from) {
    window.root = to;
    return;
  }
  for (auto& [id, node] : layout.nodes) {
    if (auto* split = std::get_if<DockSplit>(&node)) {
      if (split->first == from) { split->first = to; return; }
      if (split->second == from) { split->second = to; return; }
    }
  }
}

void collapse(DockLayout& layout, DockNodeId group) {
  const auto owner = layout.window_of(group);
  auto& window = layout.windows.at(owner);
  if (window.root == group) {
    window.maximized = false;
    if (owner != dock_main) {
      layout.windows.erase(owner);
      layout.nodes.erase(group);
    }
    return;
  }
  for (const auto& [id, node] : layout.nodes) {
    const auto* split = std::get_if<DockSplit>(&node);
    if (!split || (split->first != group && split->second != group)) continue;
    const auto sibling = split->first == group ? split->second : split->first;
    replace_child(layout, window, id, sibling);
    if (window.focus == group) {
      window.focus = first_group(layout, sibling);
      window.maximized = false;
    }
    layout.nodes.erase(group);
    layout.nodes.erase(id);
    return;
  }
}

} // namespace

bool remove(DockLayout& layout, PanelId panel) {
  const auto source = layout.group_of(panel);
  if (!source) return false;
  auto& tabs = std::get<DockTabs>(layout.nodes.at(source));
  const auto next = tabs.panels.erase(std::ranges::find(tabs.panels, panel));
  if (tabs.panels.empty()) {
    tabs.active = 0;
    collapse(layout, source);
  } else if (tabs.active == panel) {
    tabs.active = next == tabs.panels.end() ? tabs.panels.back() : *next;
  }
  return true;
}

bool move(DockLayout& layout, PanelId panel, DockDrop target) {
  if (!layout.tabs(target.group) || target.edge < DockEdge::center ||
      target.edge > DockEdge::bottom) return false;
  if (target.edge == DockEdge::center) {
    if (layout.group_of(panel) == target.group) {
      std::erase(std::get<DockTabs>(layout.nodes.at(target.group)).panels, panel);
    } else if (!remove(layout, panel)) return false;
    auto& tabs = std::get<DockTabs>(layout.nodes.at(target.group));
    const auto index = std::min(target.index, tabs.panels.size());
    tabs.panels.insert(tabs.panels.begin() + index, panel);
    tabs.active = panel;
    layout.windows.at(layout.window_of(target.group)).focus = target.group;
    return true;
  }

  const auto owner = layout.window_of(target.group);
  if (!remove(layout, panel) || !layout.windows.contains(owner)) return false;
  auto& window = layout.windows.at(owner);
  const DockNodeId anchor = target.outer ? window.root : target.group;
  if (!layout.nodes.contains(anchor)) return false;
  if (const auto* tabs = layout.tabs(anchor); tabs && tabs->panels.empty()) return false;
  const auto group = layout.nodes.rbegin()->first + 1;
  const auto branch = group + 1;
  if (!group || !branch) return false;
  const bool before = target.edge == DockEdge::left || target.edge == DockEdge::top;
  const bool horizontal = target.edge == DockEdge::left || target.edge == DockEdge::right;
  const float share = target.outer ? 0.25F : 0.5F;
  replace_child(layout, window, anchor, branch);
  layout.nodes.emplace(group, DockTabs{{panel}, panel});
  layout.nodes.emplace(branch, DockSplit{
      horizontal ? DockAxis::horizontal : DockAxis::vertical, before ? share : 1 - share,
      before ? group : anchor, before ? anchor : group});
  window.focus = group;
  window.maximized = false;
  return true;
}

bool detach(DockLayout& layout, PanelId panel, Rect bounds, bool whole_group) {
  const auto source = layout.group_of(panel);
  if (!source) return false;
  const auto owner = layout.window_of(source);
  const auto& window = layout.windows.at(owner);
  if (owner != dock_main && window.root == source &&
      (whole_group || layout.tabs(source)->panels.size() == 1)) return false;
  const auto id = layout.windows.rbegin()->first + 1;
  const auto group = layout.nodes.rbegin()->first + 1;
  if (!id || !group) return false;
  DockTabs moving;
  if (whole_group) {
    auto& tabs = std::get<DockTabs>(layout.nodes.at(source));
    moving = std::exchange(tabs, DockTabs{});
    collapse(layout, source);
  } else {
    moving = DockTabs{{panel}, panel};
    remove(layout, panel);
  }
  layout.nodes.emplace(group, std::move(moving));
  layout.windows.emplace(id, DockWindow{group, group, false, bounds});
  return true;
}

} // namespace cgpui::dock_detail
