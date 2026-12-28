#pragma once

#include "cgpui/dock/host.hpp"
#include "cgpui/ui/splitter.hpp"

namespace cgpui {

struct DockHost::State {
  struct Divider {
    DockAxis axis;
    float first_min;
    float second_min;
    Splitter splitter;
  };
  struct Press {
    PanelId panel;
    DockNodeId group;
    ElementId capture;
    Point origin;
    std::uint64_t revision;
    bool close;
    bool dragging = false;
  };

  DockSession& session;
  DockWindowId window;
  DockHostOptions options;
  Rect bounds;
  DpiScale scale;
  std::map<DockNodeId, TabStrip> strips;
  std::map<DockNodeId, Divider> dividers;
  std::map<DockNodeId, Size> minima;
  DockNodeId measured_root = 0;
  std::uint64_t measured_revision = 0;
  std::vector<DockPane> panes;
  std::optional<Press> press;
  std::optional<DockPreview> target;
  DockNodeId last_focus = 0;
  bool request_focus = false;

  Size measure(DockNodeId id);
  void place(DockNodeId id, Rect area, const WorkbenchTheme& theme);
  void place_tabs(DockNodeId id, const DockTabs& tabs, Rect area, const WorkbenchTheme& theme);
  std::optional<DockPreview> pick(PanelId panel, Point p) const;
  bool shortcut(const KeyboardKey& key, const WindowRuntimeContext& context);
  void update(Point point);
  void release(const WindowRuntimeContext& context, std::optional<Point> point);
};

} // namespace cgpui
