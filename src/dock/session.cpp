#include "cgpui/dock/session.hpp"

#include "model_internal.hpp"

#include <stdexcept>
#include <utility>

namespace cgpui {

DockSession::DockSession(std::vector<TabItem> panels, DockCallbacks callbacks)
    : callbacks_(std::move(callbacks)) {
  auto& tabs = std::get<DockTabs>(layout_.nodes.at(1));
  for (auto& panel : panels) {
    tabs.panels.push_back(panel.id);
    panels_.emplace(panel.id, std::move(panel));
  }
  if (!tabs.panels.empty()) tabs.active = tabs.panels.front();
  if (!layout_.valid()) throw std::invalid_argument("Invalid Dock panel IDs or count");
}

const DockLayout& DockSession::layout() const { return layout_; }
const TabItem& DockSession::panel(PanelId id) const { return panels_.at(id); }
std::uint64_t DockSession::revision() const { return revision_; }

void DockSession::notify() {
  ++revision_;
  if (callbacks_.changed) callbacks_.changed();
}

bool DockSession::publish(DockLayout next) {
  if (staging_ || !next.valid()) return false;
  std::vector<DockWindowId> staged;
  staged.reserve(next.windows.size());
  staging_ = true;
  const auto rollback = [&] {
    for (const auto opened : staged) callbacks_.retire(opened);
    staging_ = false;
  };
  try {
    for (const auto& [id, window] : next.windows) {
      if (layout_.windows.contains(id)) continue;
      if (!callbacks_.open || !callbacks_.retire || !callbacks_.open(id, window.bounds)) {
        rollback();
        return false;
      }
      staged.push_back(id);
    }
  } catch (...) {
    rollback();
    throw;
  }
  std::swap(layout_, next);
  for (const auto& [id, window] : next.windows)
    if (!layout_.windows.contains(id)) callbacks_.retire(id);
  staging_ = false;
  notify();
  return true;
}

bool DockSession::restore(DockLayout layout) {
  if (layout.nodes.size() > dock_detail::max_nodes) return false;
  for (const auto& [id, node] : layout.nodes)
    if (const auto* tabs = std::get_if<DockTabs>(&node)) {
      if (tabs->panels.size() > panels_.size()) return false;
      for (const auto panel : tabs->panels)
        if (!panels_.contains(panel)) return false;
    }
  return publish(std::move(layout));
}

bool DockSession::select(PanelId panel) {
  const auto group = layout_.group_of(panel);
  if (!group || staging_) return false;
  auto& window = layout_.windows.at(layout_.window_of(group));
  auto& tabs = std::get<DockTabs>(layout_.nodes.at(group));
  if (window.focus == group && tabs.active == panel) return true;
  window.focus = group;
  tabs.active = panel;
  notify();
  return true;
}

bool DockSession::maximize(DockNodeId group) {
  if (staging_ || !layout_.tabs(group)) return false;
  auto& window = layout_.windows.at(layout_.window_of(group));
  window.maximized = !window.maximized || window.focus != group;
  window.focus = group;
  notify();
  return true;
}

bool DockSession::resize(DockNodeId id, float fraction) {
  if (staging_ || !(fraction > 0 && fraction < 1) || !layout_.nodes.contains(id)) return false;
  auto* split = std::get_if<DockSplit>(&layout_.nodes.at(id));
  if (!split) return false;
  if (split->fraction != fraction) {
    split->fraction = fraction;
    notify();
  }
  return true;
}

bool DockSession::close(PanelId panel) {
  if (staging_ || !layout_.group_of(panel) || !panels_.at(panel).closable) return false;
  const auto before = revision_;
  if (callbacks_.confirm_close && !callbacks_.confirm_close(panel)) return false;
  if (before != revision_) return false;
  auto next = layout_;
  return dock_detail::remove(next, panel) && publish(std::move(next));
}

bool DockSession::move(PanelId panel, DockDrop target) {
  auto next = layout_;
  return dock_detail::move(next, panel, target) && publish(std::move(next));
}

bool DockSession::detach(PanelId panel, Rect bounds, bool whole_group) {
  auto next = layout_;
  return dock_detail::detach(next, panel, bounds, whole_group) && publish(std::move(next));
}

bool DockSession::return_window(DockWindowId id) {
  if (id == dock_main || !layout_.windows.contains(id)) return false;
  auto next = layout_;
  auto& main = next.windows.at(dock_main);
  const auto& source = next.windows.at(id);
  const auto active = next.tabs(source.focus)->active;
  auto& target = std::get<DockTabs>(next.nodes.at(main.focus));
  const auto merge = [&](auto& self, DockNodeId node) -> void {
    if (const auto* tabs = next.tabs(node)) {
      target.panels.insert(target.panels.end(), tabs->panels.begin(), tabs->panels.end());
    } else {
      const auto split = std::get<DockSplit>(next.nodes.at(node));
      self(self, split.first);
      self(self, split.second);
    }
    next.nodes.erase(node);
  };
  merge(merge, source.root);
  target.active = active;
  next.windows.erase(id);
  return publish(std::move(next));
}

} // namespace cgpui
