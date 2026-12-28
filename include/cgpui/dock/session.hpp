#pragma once

#include "cgpui/dock/layout.hpp"
#include "cgpui/ui/tab_strip.hpp"

#include <functional>
#include <map>
#include <vector>

namespace cgpui {

// UI-thread callbacks. Open stages a real window before publishing the layout;
// retire must not throw, and must also handle a staged window if another
// open fails. Failed opens clean up their own partial resources.
struct DockCallbacks {
  std::function<bool(DockWindowId, Rect)> open;
  std::function<void(DockWindowId)> retire;
  std::function<bool(PanelId)> confirm_close;
  std::function<void()> changed;
};

class DockSession {
 public:
  explicit DockSession(std::vector<TabItem> panels, DockCallbacks callbacks = {});
  DockSession(const DockSession&) = delete;
  DockSession& operator=(const DockSession&) = delete;

  [[nodiscard]] const DockLayout& layout() const;
  [[nodiscard]] const TabItem& panel(PanelId id) const;
  [[nodiscard]] std::uint64_t revision() const;

  bool select(PanelId panel);
  bool maximize(DockNodeId group);
  bool resize(DockNodeId split, float fraction);
  bool close(PanelId panel);
  bool move(PanelId panel, DockDrop target);
  bool detach(PanelId panel, Rect bounds = DockWindow{}.bounds, bool whole_group = false);
  bool return_window(DockWindowId window);
  bool restore(DockLayout layout);

 private:
  bool publish(DockLayout next);
  void notify();

  DockLayout layout_;
  std::map<PanelId, TabItem> panels_;
  DockCallbacks callbacks_;
  std::uint64_t revision_ = 0;
  bool staging_ = false;
};

} // namespace cgpui
