#pragma once

#include "cgpui/dock/session.hpp"

#include <memory>
#include <optional>
#include <span>

namespace cgpui {

struct DockPane {
  DockNodeId group;
  PanelId active;
  Rect bounds;
  Rect content;
};

struct DockPreview {
  DockWindowId window; // zero means detach; bounds then place the new window
  DockDrop drop;
  Rect bounds;
};

struct DockHostOptions {
  Size minimum{140, 96};
  // Translate client coordinates outside this host into another host's
  // hit_test result, a new window placement, or null to reject the drop.
  std::function<std::optional<DockPreview>(PanelId, Point)> outside;
  std::function<void(std::optional<DockPreview>)> preview_changed;
  Size floating_size = DockWindow{}.bounds.size;
};

using DockPainter = std::function<void(PaintList&, PanelId, Rect)>;

// One host per runtime window. The session and panel documents outlive hosts.
class DockHost {
 public:
  explicit DockHost(DockSession& session, DockWindowId window = dock_main,
                    DockHostOptions options = {});
  ~DockHost();

  void layout(Rect bounds, DpiScale scale, const WorkbenchTheme& theme);
  [[nodiscard]] std::span<const DockPane> panes() const;
  [[nodiscard]] std::optional<Rect> tab_rect(PanelId panel) const;
  [[nodiscard]] std::optional<DockPreview> hit_test(PanelId panel, Point point) const;
  [[nodiscard]] std::optional<DockPreview> preview() const;
  // Called in the source window when its desktop mapping is invalidated.
  bool cancel_drag(const WindowRuntimeContext& context);

  void append_elements(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent);
  // After append_elements, if the focused pane has lost its content
  // (e.g. below minimum size), fall back to its tabs, not a reused ID.
  void fallback_to_tabs(WidgetTreeBuilder& builder) const;
  // A pane becoming usable again should not interrupt a divider resize.
  [[nodiscard]] bool divider_focused() const;
  EventResult handle_event(const PlatformEvent& event, const WindowRuntimeContext& context);
  void paint(PaintList& list, const WorkbenchTheme& theme, const DockPainter& paint_panel,
             std::optional<DockPreview> external = {}) const;

 private:
  struct State;
  std::unique_ptr<State> state_;
};

} // namespace cgpui
